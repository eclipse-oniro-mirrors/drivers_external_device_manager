/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#ifndef AUDIO_CAPTURE_CLIENT_H
#define AUDIO_CAPTURE_CLIENT_H

#include <algorithm>
#include <condition_variable>
#include <mutex>
#include <system_error>
#include <thread>
#include <vector>

#include "audio_ddk_types.h"
#include "v1_0/audio_ddk_service.h"

// 每个客户端句柄独立管理交付线程；应用回调在该线程串行执行。
class AudioCaptureClient {
public:
    using Ddk = OHOS::HDI::Usb::AudioDdk::V1_0::IAudioDdk;
    using Device = OHOS::HDI::Usb::AudioDdk::V1_0::AudioDdkDevice;

    // 启动前创建等待线程；成功后才允许线程发起同步读取。
    int32_t Start(const OHOS::sptr<Ddk>& proxy, const Device& device,
        AudioCaptureCallback dataCallback, AudioCaptureErrorCallback errorCallback)
    {
        if (!JoinFinished()) {
            return AUDIO_DDK_INVALID_OPERATION;
        }
        AudioCaptureCallback previousData;
        AudioCaptureErrorCallback previousError;
        bool previousNotified;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (capturing_) {
                return AUDIO_DDK_INVALID_OPERATION;
            }
            proxy_ = proxy;
            device_ = device;
            previousData = dataCallback_;
            previousError = errorCallback_;
            previousNotified = errorNotified_;
            dataCallback_ = dataCallback;
            errorCallback_ = errorCallback;
            errorNotified_ = false;
            drain_ = false;
            stop_ = false;
            paused_ = false;
            ready_ = false;
            lastError_ = AUDIO_DDK_SUCCESS;
        }
        if (dataCallback != nullptr) {
            int32_t ret = CreateThread();
            if (ret != AUDIO_DDK_SUCCESS) {
                RestoreCallbacks(previousData, previousError, previousNotified);
                return ret;
            }
        }
        int32_t ret = Translate(proxy->StartCaptureRead(device));
        {
            std::lock_guard<std::mutex> lock(mutex_);
            capturing_ = ret == AUDIO_DDK_SUCCESS;
            stop_ = ret != AUDIO_DDK_SUCCESS;
            ready_ = true;
        }
        cv_.notify_all();
        if (ret != AUDIO_DDK_SUCCESS) {
            Join();
            RestoreCallbacks(previousData, previousError, previousNotified);
        }
        return ret;
    }

    // 先发布停止状态，服务控制请求负责唤醒在途同步读取。
    void RequestStop()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stop_ = true;
        ready_ = true;
        cv_.notify_all();
    }

    // 调用方已确认服务停止或死亡后，等待线程和已进入回调全部退出。
    void FinishStop()
    {
        Join();
        std::lock_guard<std::mutex> lock(mutex_);
        capturing_ = false;
    }

    // Flush 暂停后续读取；在途读取由服务更新清空序号并唤醒。
    void PauseDelivery()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        paused_ = true;
    }

    void FinishFlush(bool success)
    {
        std::unique_lock<std::mutex> lock(mutex_);
        if (success) {
            cv_.wait(lock, [this]() { return !reading_ && !callbackActive_; });
        }
        if (success) {
            pending_.clear();
            pendingOverflow_ = false;
        }
        paused_ = false;
        cv_.notify_all();
    }

    // 保存已成功配置的完整 PCM 帧长度，供停止后主动读取保留批次。
    void SetFrameBytes(uint32_t frameBytes)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        frameBytes_ = frameBytes;
    }

    // 先消费客户端已取回的前缀，确保转为主动 Read 后仍保持录音顺序。
    bool ReadPending(uint8_t* data, uint32_t length, uint32_t& actual, bool& overflow)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!done_ || pending_.empty()) {
            return false;
        }
        size_t count = std::min<size_t>(length, pending_.size());
        count -= count % frameBytes_;
        std::copy_n(pending_.data(), count, data);
        actual = static_cast<uint32_t>(count);
        overflow = count > 0 && pendingOverflow_;
        if (count > 0) {
            pending_.erase(pending_.begin(), pending_.begin() + count);
            pendingOverflow_ = false;
        }
        return true;
    }

    // 停流后的客户端排空：先交付保留批次，再读取服务剩余完整帧。
    int32_t Drain()
    {
        if (!JoinFinished()) {
            return AUDIO_DDK_INVALID_OPERATION;
        }
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (capturing_ || dataCallback_ == nullptr) {
                return AUDIO_DDK_INVALID_OPERATION;
            }
            drain_ = true;
            stop_ = false;
            ready_ = true;
            paused_ = false;
            lastError_ = AUDIO_DDK_SUCCESS;
        }
        int32_t ret = CreateThread();
        if (ret != AUDIO_DDK_SUCCESS) {
            return ret;
        }
        Join();
        std::lock_guard<std::mutex> lock(mutex_);
        return lastError_;
    }

private:
    static constexpr uint32_t BATCH_BYTES = 512 * 1024;
    static constexpr uint32_t READ_DATA = OHOS::HDI::Usb::AudioDdk::V1_0::CAPTURE_READ_DATA;
    static constexpr uint32_t READ_STOPPED = OHOS::HDI::Usb::AudioDdk::V1_0::CAPTURE_READ_STOPPED;
    static constexpr uint32_t READ_INTERRUPTED = OHOS::HDI::Usb::AudioDdk::V1_0::CAPTURE_READ_INTERRUPTED;
    static constexpr uint32_t READ_CONTINUE = OHOS::HDI::Usb::AudioDdk::V1_0::CAPTURE_READ_CONTINUE;

    void RestoreCallbacks(AudioCaptureCallback data, AudioCaptureErrorCallback error, bool notified)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        dataCallback_ = data;
        errorCallback_ = error;
        errorNotified_ = notified;
    }

    // 内部 HDI 错误保持既有公开错误码映射。
    static int32_t Translate(int32_t ret)
    {
        if (ret == 0 || ret == AUDIO_DDK_NO_PERM || ret == AUDIO_DDK_INVALID_PARAMETER ||
            (ret >= AUDIO_DDK_MEMORY_ERROR && ret <= AUDIO_DDK_NOT_SUPPORTED)) {
            return ret;
        }
        return AUDIO_DDK_SERVICE_ERROR;
    }

    bool JoinFinished()
    {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (!done_) {
                return false;
            }
        }
        Join();
        return true;
    }

    void Join()
    {
        if (thread_.joinable()) {
            thread_.join();
        }
    }

    int32_t CreateThread()
    {
        try {
            // 单批次容量在启动服务前准备；后续通过交换复用接收空间。
            pending_.reserve(BATCH_BYTES);
            receive_.reserve(BATCH_BYTES);
            done_ = false;
            thread_ = std::thread(&AudioCaptureClient::Run, this);
        } catch (const std::bad_alloc&) {
            done_ = true;
            return AUDIO_DDK_MEMORY_ERROR;
        } catch (const std::system_error&) {
            done_ = true;
            return AUDIO_DDK_IO_ERROR;
        }
        return AUDIO_DDK_SUCCESS;
    }

    // 在锁内认领本次回调，再释放锁执行应用函数，控制操作可等待回调结束。
    void Deliver(std::unique_lock<std::mutex>& lock)
    {
        callbackActive_ = true;
        auto callback = dataCallback_;
        lock.unlock();
        callback(pending_.data(), static_cast<uint32_t>(pending_.size()), pendingOverflow_);
        lock.lock();
        callbackActive_ = false;
        pending_.clear();
        pendingOverflow_ = false;
        cv_.notify_all();
    }

    void ReportError(std::unique_lock<std::mutex>& lock, int32_t error)
    {
        lastError_ = error;
        if (stop_ || errorNotified_ || errorCallback_ == nullptr) {
            return;
        }
        errorNotified_ = true;
        callbackActive_ = true;
        auto callback = errorCallback_;
        lock.unlock();
        callback(error);
        lock.lock();
        callbackActive_ = false;
        cv_.notify_all();
    }

    // 服务返回空闲控制状态时继续等待，停止且取空时完成本轮交付。
    bool Receive(std::unique_lock<std::mutex>& lock)
    {
        reading_ = true;
        uint64_t generation = generation_;
        uint64_t next = generation;
        uint32_t state = READ_STOPPED;
        bool overflow = false;
        bool drain = drain_;
        lock.unlock();
        int32_t ret = Translate(proxy_->ReadCaptureWait(device_, BATCH_BYTES, drain, generation,
            receive_, overflow, state, next));
        lock.lock();
        reading_ = false;
        generation_ = next;
        cv_.notify_all();
        if (ret == AUDIO_DDK_SUCCESS && state == READ_DATA) {
            if (receive_.empty() || receive_.size() > BATCH_BYTES) {
                ret = AUDIO_DDK_SERVICE_ERROR;
            } else {
                pending_.swap(receive_);
                receive_.clear();
                pendingOverflow_ = overflow;
            }
        } else if (ret == AUDIO_DDK_SUCCESS && state != READ_STOPPED && state != READ_INTERRUPTED &&
            state != READ_CONTINUE) {
            ret = AUDIO_DDK_SERVICE_ERROR;
        }
        if (ret != AUDIO_DDK_SUCCESS) {
            ReportError(lock, ret);
            return false;
        }
        return state != READ_STOPPED;
    }

    void Run()
    {
        std::unique_lock<std::mutex> lock(mutex_);
        cv_.wait(lock, [this]() { return ready_ || stop_; });
        while (!stop_) {
            cv_.wait(lock, [this]() { return !paused_ || stop_; });
            if (stop_) {
                break;
            }
            if (!pending_.empty()) {
                Deliver(lock);
            } else if (!Receive(lock)) {
                break;
            }
        }
        done_ = true;
        cv_.notify_all();
    }

    std::mutex mutex_;
    std::condition_variable cv_;
    std::thread thread_;
    OHOS::sptr<Ddk> proxy_;
    Device device_{};
    AudioCaptureCallback dataCallback_ = nullptr;
    AudioCaptureErrorCallback errorCallback_ = nullptr;
    std::vector<uint8_t> pending_; // 已取回但尚未进入应用回调的完整帧批次。
    std::vector<uint8_t> receive_; // 为下一次同步读取复用的接收空间。
    uint64_t generation_ = 0;
    uint32_t frameBytes_ = 1;
    bool pendingOverflow_ = false;
    bool capturing_ = false;
    bool stop_ = true;
    bool paused_ = false;
    bool ready_ = false;
    bool done_ = true;
    bool reading_ = false;
    bool callbackActive_ = false;
    bool drain_ = false;
    bool errorNotified_ = false;
    int32_t lastError_ = AUDIO_DDK_SUCCESS;
};

#endif // AUDIO_CAPTURE_CLIENT_H
