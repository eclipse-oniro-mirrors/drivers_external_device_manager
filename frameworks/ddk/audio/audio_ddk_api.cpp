/*
 * Copyright (C) 2026 HiHope Open Source Organization.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "audio_ddk_api.h"
#include "audio_ddk_types.h"

#ifdef ENABLE_EXTERNAL_DEVICE_DDK_SERVICE
#include <hdf_base.h>
#include <hdf_log.h>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cinttypes>
#include <condition_variable>
#include <iproxy_broker.h>
#include <memory>
#include <mutex>
#include <new>
#include <pthread.h>
#include <securec.h>
#include <utility>
#include <vector>

#include "v1_0/audio_ddk_service.h"
#include "edm_errors.h"
#include "hilog_wrapper.h"
#include "ipc_error_code.h"

using namespace OHOS;
using namespace OHOS::ExternalDeviceManager;
using OHOS::HDI::Usb::AudioDdk::V1_0::AudioDdkDevice;
using OHOS::HDI::Usb::AudioDdk::V1_0::IAudioDdk;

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
        if (threadCreated_) {
            pthread_join(thread_, nullptr);
            threadCreated_ = false;
        }
    }

    int32_t CreateThread()
    {
        done_ = false;
        const int error = pthread_create(
            &thread_, nullptr,
            [](void* context) -> void* {
                static_cast<AudioCaptureClient*>(context)->Run();
                return nullptr;
            },
            this);
        if (error != 0) {
            done_ = true;
            return error == ENOMEM ? AUDIO_DDK_MEMORY_ERROR : AUDIO_DDK_IO_ERROR;
        }
        threadCreated_ = true;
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
    pthread_t thread_ {};
    bool threadCreated_ = false;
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

struct DeathRecipientRegistration {
    sptr<IRemoteObject> remote;
    sptr<IRemoteObject::DeathRecipient> recipient;
};

// 保存一次客户端服务连接及其死亡监听；设备句柄持有打开时的原始连接。
struct AudioConnection {
    std::atomic<bool> remoteDied{false}; // 记录死亡监听确认的服务失效状态。
    DeathRecipientRegistration registration;
};

class AudioDdkDeathRecipient : public IRemoteObject::DeathRecipient {
public:
    explicit AudioDdkDeathRecipient(const std::shared_ptr<AudioConnection> &connection)
        : connection_(connection)
    {
    }

    void OnRemoteDied(const wptr<IRemoteObject> &object) override;

private:
    std::weak_ptr<AudioConnection> connection_;
};

namespace {
constexpr uint32_t MAX_WRITE_SIZE = 64 * 1024;
// USB 控制传输的 wLength 字段为 16 位。
constexpr uint32_t MAX_CONTROL_TRANSFER_SIZE = 65535;
constexpr uint8_t USB_DIR_IN = 0x80;
constexpr uint32_t DEVICE_ID_BUS_SHIFT = 32;
constexpr uint32_t LOW_32_BITS_MASK = 0xFFFFFFFF;

std::mutex g_mutex;
// 应用负责保证 Init、Release 与在途接口调用的先后顺序。
sptr<IAudioDdk> g_ddk;
std::shared_ptr<AudioConnection> g_connection;

void RemoveDeathRecipient(const DeathRecipientRegistration &registration)
{
    if (registration.remote != nullptr && registration.recipient != nullptr) {
        registration.remote->RemoveDeathRecipient(registration.recipient);
    }
}

bool IsIpcFailure(int32_t result)
{
    if (result == HDF_SUCCESS || result == AUDIO_DDK_NO_PERM ||
        result == AUDIO_DDK_INVALID_PARAMETER) {
        return false;
    }
    // 服务返回 Audio 错误码；生成代理的请求编码和响应解码失败都可能返回
    // HDF_ERR_INVALID_PARAM，因此需要与服务业务错误区分。
    return result < AUDIO_DDK_MEMORY_ERROR || result > AUDIO_DDK_NOT_SUPPORTED ||
        result == AUDIO_DDK_SERVICE_ERROR;
}

int32_t TransToDdkErrCode(int32_t result, const char *operation)
{
    if (result == HDF_SUCCESS) {
        return AUDIO_DDK_SUCCESS;
    }
    if (IsIpcFailure(result)) {
        EDM_LOGE(MODULE_AUDIO_DDK, "%{public}s: HDI request/reply failed, result=%{public}d",
            operation, result);
        return AUDIO_DDK_SERVICE_ERROR;
    }
    return result;
}

// 发送 IPC 前检查服务代理、原连接关联和死亡标志。
int32_t CheckConnection(const std::shared_ptr<AudioConnection> &connection)
{
    if (connection == nullptr) {
        EDM_LOGE(MODULE_AUDIO_DDK, "no audio connection");
        return AUDIO_DDK_INIT_ERROR;
    }
    if (connection->remoteDied.load()) {
        EDM_LOGE(MODULE_AUDIO_DDK, "audio connection died");
        return AUDIO_DDK_SERVICE_ERROR;
    }
    if (g_ddk == nullptr) {
        EDM_LOGE(MODULE_AUDIO_DDK, "audio ddk is null");
        return AUDIO_DDK_INIT_ERROR;
    }
    if (g_connection != connection) {
        EDM_LOGE(MODULE_AUDIO_DDK, "audio connection replaced");
        return AUDIO_DDK_SERVICE_ERROR;
    }
    return AUDIO_DDK_SUCCESS;
}

uint32_t GetBusNum(uint64_t deviceId)
{
    return static_cast<uint32_t>(deviceId >> DEVICE_ID_BUS_SHIFT);
}

uint32_t GetDevAddr(uint64_t deviceId)
{
    return static_cast<uint32_t>(deviceId & LOW_32_BITS_MASK);
}

// Open 响应未确认时，尝试回收服务可能已经创建的设备资源。
void ReclaimOpenDevice(const std::shared_ptr<AudioConnection> &connection, uint64_t deviceId)
{
    if (CheckConnection(connection) != AUDIO_DDK_SUCCESS) {
        return;
    }
    AudioDdkDevice hdiDevice{};
    hdiDevice.busNum = GetBusNum(deviceId);
    hdiDevice.devAddr = GetDevAddr(deviceId);
    int32_t result = g_ddk->Close(hdiDevice);
    if (result != HDF_SUCCESS) {
        EDM_LOGE(MODULE_AUDIO_DDK, "Open reclaim failed, result=%{public}d", result);
    }
}
} // 结束匿名命名空间。

// 客户端设备句柄：持有远端设备地址、采集回调引用和原始服务连接。
struct Audio_Device {
    std::atomic<uint64_t> pcmTraceWrites{0};
    AudioDdkDevice impl; // 服务端使用的 USB 总线号与设备地址。
    AudioCaptureClient capture; // 本地交付线程、回调及未消费批次。
    std::shared_ptr<AudioConnection> connection;
} __attribute__ ((aligned(8)));

namespace {
int32_t CheckDeviceConnection(const Audio_Device *dev)
{
    if (dev == nullptr) {
        EDM_LOGE(MODULE_AUDIO_DDK, "param is null");
        return AUDIO_DDK_INVALID_PARAMETER;
    }
    return CheckConnection(dev->connection);
}
} // 结束匿名命名空间。

// 只销毁客户端句柄；调用方已确认远端清理完成或原服务死亡。
void DeleteAudioDevice(Audio_Device **dev)
{
    EDM_LOGI(MODULE_AUDIO_DDK, "DeleteAudioDevice");
    if (*dev != nullptr) {
        (*dev)->capture.RequestStop();
        (*dev)->capture.FinishStop();
        delete *dev;
        *dev = nullptr;
    }
}

// 为单元测试创建关联当前模块连接的客户端句柄。
Audio_Device *NewAudioDevice()
{
    auto *device = new (std::nothrow) Audio_Device();
    if (device != nullptr) {
        device->connection = g_connection;
    }
    return device;
}

// 为单元测试注入 HDI 服务，并建立与模拟服务对应的客户端连接。
void SetDdk(sptr<IAudioDdk> &ddk)
{
    auto connection = ddk == nullptr ? nullptr : std::make_shared<AudioConnection>();
    DeathRecipientRegistration detached;
    sptr<IAudioDdk> oldDdk;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        if (g_connection != nullptr) {
            detached = std::exchange(g_connection->registration, {});
        }
        oldDdk = std::exchange(g_ddk, ddk);
        g_connection = std::move(connection);
    }
    RemoveDeathRecipient(detached);
}

void AudioDdkDeathRecipient::OnRemoteDied(const wptr<IRemoteObject> &object)
{
    auto connection = connection_.lock();
    if (connection == nullptr) {
        return;
    }
    auto remote = object.promote();
    DeathRecipientRegistration detached;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        auto &registration = connection->registration;
        if (registration.recipient.GetRefPtr() != this ||
            (remote != nullptr && remote != registration.remote)) {
            return;
        }
        connection->remoteDied.store(true);
        // 死亡回调标记原连接状态，保留在途 IPC 的代理引用；Init 负责待完成的监听登记。
        if (g_connection == connection) {
            detached = std::exchange(registration, {});
        }
    }
    RemoveDeathRecipient(detached);
}

int32_t OH_AudioDdk_Init(void)
{
    EDM_LOGI(MODULE_AUDIO_DDK, "OH_AudioDdk_Init enter.");
    auto connection = g_connection;
    int32_t result = CheckConnection(connection);
    if (result == AUDIO_DDK_SUCCESS) {
        return TransToDdkErrCode(g_ddk->Init(), __func__);
    }

    auto proxy = IAudioDdk::Get();
    if (proxy == nullptr) {
        EDM_LOGE(MODULE_AUDIO_DDK, "get audio ddk service failed");
        return AUDIO_DDK_INIT_ERROR;
    }
    auto remote = OHOS::HDI::hdi_objcast<IAudioDdk>(proxy);
    if (remote == nullptr) {
        EDM_LOGE(MODULE_AUDIO_DDK, "get audio ddk remote object failed");
        return AUDIO_DDK_INIT_ERROR;
    }

    result = TransToDdkErrCode(proxy->Init(), __func__);
    if (result != AUDIO_DDK_SUCCESS) {
        return result;
    }

    std::shared_ptr<AudioConnection> newConnection(new (std::nothrow) AudioConnection());
    if (newConnection == nullptr) {
        return AUDIO_DDK_MEMORY_ERROR;
    }
    auto &registration = newConnection->registration;
    registration.remote = remote;
    registration.recipient = new (std::nothrow) AudioDdkDeathRecipient(newConnection);
    if (registration.recipient == nullptr) {
        return AUDIO_DDK_MEMORY_ERROR;
    }
    if (!registration.remote->AddDeathRecipient(registration.recipient)) {
        EDM_LOGE(MODULE_AUDIO_DDK, "add DeathRecipient failed");
        return AUDIO_DDK_INIT_ERROR;
    }

    DeathRecipientRegistration detached;
    sptr<IAudioDdk> oldDdk;
    std::shared_ptr<AudioConnection> oldConnection;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        if (g_connection != nullptr && CheckConnection(g_connection) == AUDIO_DDK_SUCCESS) {
            // 其他调用已发布可用连接，保留已发布连接并释放本次临时连接。
            detached = std::exchange(registration, {});
            result = AUDIO_DDK_SUCCESS;
        } else if (newConnection->remoteDied.load()) {
            detached = std::exchange(registration, {});
            result = AUDIO_DDK_SERVICE_ERROR;
        } else {
            oldConnection = g_connection;
            if (oldConnection != nullptr) {
                detached = std::exchange(oldConnection->registration, {});
            }
            oldDdk = std::exchange(g_ddk, std::move(proxy));
            g_connection = std::move(newConnection);
            result = AUDIO_DDK_SUCCESS;
        }
    }
    RemoveDeathRecipient(detached);
    (void)oldDdk;
    EDM_LOGI(MODULE_AUDIO_DDK, "OH_AudioDdk_Init result=%{public}d", result);
    return result;
}

int32_t OH_AudioDdk_Release(void)
{
    EDM_LOGI(MODULE_AUDIO_DDK, "OH_AudioDdk_Release enter.");
    auto connection = g_connection;
    if (connection == nullptr) {
        EDM_LOGE(MODULE_AUDIO_DDK, "ddk is null");
        return AUDIO_DDK_INIT_ERROR;
    }

    int32_t result = CheckConnection(connection);
    if (result == AUDIO_DDK_SUCCESS) {
        result = TransToDdkErrCode(g_ddk->Release(), __func__);
    }

    DeathRecipientRegistration detached;
    sptr<IAudioDdk> oldDdk;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        if (g_connection == connection) {
            detached = std::exchange(connection->registration, {});
            oldDdk = std::exchange(g_ddk, {});
            g_connection.reset();
        } else {
            detached = std::exchange(connection->registration, {});
            result = AUDIO_DDK_SERVICE_ERROR;
        }
    }
    RemoveDeathRecipient(detached);
    (void)oldDdk;
    EDM_LOGI(MODULE_AUDIO_DDK, "OH_AudioDdk_Release result=%{public}d", result);
    return result;
}

static int32_t SendOpen(uint64_t deviceId, uint8_t interfaceIndex, AudioDdkDevice &hdiDevice)
{
    hdiDevice = {};
    int32_t result = g_ddk->Open(deviceId, interfaceIndex, hdiDevice);
    if (result == HDF_SUCCESS &&
        (hdiDevice.busNum != GetBusNum(deviceId) || hdiDevice.devAddr != GetDevAddr(deviceId))) {
        EDM_LOGE(MODULE_AUDIO_DDK, "Open returned mismatched device output");
        result = HDF_ERR_INVALID_PARAM;
    }
    return result;
}

int32_t OH_AudioDdk_Open(uint64_t deviceId, uint8_t interfaceIndex, Audio_Device** dev)
{
    EDM_LOGI(MODULE_AUDIO_DDK, "OH_AudioDdk_Open enter: deviceId:%{public}" PRIu64 ", interfaceIndex:%{public}d",
        deviceId, interfaceIndex);
    if (dev == nullptr) {
        EDM_LOGE(MODULE_AUDIO_DDK, "param is null");
        return AUDIO_DDK_INVALID_PARAMETER;
    }
    std::unique_ptr<Audio_Device> device(new (std::nothrow) Audio_Device());
    if (device == nullptr) {
        EDM_LOGE(MODULE_AUDIO_DDK, "malloc failed");
        return AUDIO_DDK_MEMORY_ERROR;
    }
    auto connection = g_connection;
    int32_t result = CheckConnection(connection);
    if (result != AUDIO_DDK_SUCCESS) {
        return result;
    }

    AudioDdkDevice hdiDevice{};
    result = SendOpen(deviceId, interfaceIndex, hdiDevice);
    if (result != HDF_SUCCESS) {
        if (IsIpcFailure(result)) {
            // 打开结果未确认时，按 deviceId 尝试回收一次，再向应用返回原始的
            // Open 通信错误，保留本次调用的原始失败原因。
            ReclaimOpenDevice(connection, deviceId);
        }
        return TransToDdkErrCode(result, __func__);
    }

    device->impl = hdiDevice;
    device->connection = std::move(connection);
    *dev = device.release();
    EDM_LOGI(MODULE_AUDIO_DDK, "OH_AudioDdk_Open success.");
    return AUDIO_DDK_SUCCESS;
}

int32_t OH_AudioDdk_Close(Audio_Device** dev)
{
    EDM_LOGI(MODULE_AUDIO_DDK, "OH_AudioDdk_Close enter.");
    if (dev == nullptr || *dev == nullptr) {
        EDM_LOGE(MODULE_AUDIO_DDK, "param is null");
        return AUDIO_DDK_INVALID_PARAMETER;
    }
    Audio_Device *device = *dev;
    device->capture.RequestStop();
    auto connection = device->connection;
    if (connection == nullptr) {
        EDM_LOGE(MODULE_AUDIO_DDK, "device has no connection");
        return AUDIO_DDK_INIT_ERROR;
    }
    if (connection->remoteDied.load()) {
        DeleteAudioDevice(dev);
        return AUDIO_DDK_SUCCESS;
    }

    int32_t result = CheckConnection(connection);
    if (result != AUDIO_DDK_SUCCESS) {
        return result;
    }
    result = g_ddk->Close(device->impl);
    if (result == AUDIO_DDK_DEVICE_NOT_FOUND) {
        // 服务已无归属本进程的该设备资源，本地清理完成即可结束 Close。
        result = HDF_SUCCESS;
    }
    result = TransToDdkErrCode(result, __func__);
    if (result != AUDIO_DDK_SUCCESS) {
        if (connection->remoteDied.load()) {
            DeleteAudioDevice(dev);
            return AUDIO_DDK_SUCCESS;
        }
        return result;
    }
    DeleteAudioDevice(dev);
    return AUDIO_DDK_SUCCESS;
}

int32_t OH_AudioDdk_StartPlay(Audio_Device* dev)
{
    int32_t result = CheckDeviceConnection(dev);
    if (result != AUDIO_DDK_SUCCESS) {
        return result;
    }
    return TransToDdkErrCode(g_ddk->StartPlay(dev->impl), __func__);
}

int32_t OH_AudioDdk_StopPlay(Audio_Device* dev)
{
    EDM_LOGI(MODULE_AUDIO_DDK, "OH_AudioDdk_StopPlay enter.");
    int32_t result = CheckDeviceConnection(dev);
    if (result != AUDIO_DDK_SUCCESS) {
        return result;
    }
    return TransToDdkErrCode(g_ddk->StopPlay(dev->impl), __func__);
}

int32_t OH_AudioDdk_StartCapture(
    Audio_Device* dev, AudioCaptureCallback dataCallback, AudioCaptureErrorCallback errorCallback)
{
    if (dev == nullptr || (dataCallback == nullptr) != (errorCallback == nullptr)) {
        return AUDIO_DDK_INVALID_PARAMETER;
    }
    int32_t ret = CheckDeviceConnection(dev);
    if (ret != AUDIO_DDK_SUCCESS) {
        return ret;
    }
    return dev->capture.Start(g_ddk, dev->impl, dataCallback, errorCallback);
}

int32_t OH_AudioDdk_StopCapture(Audio_Device* dev)
{
    if (dev == nullptr) {
        return AUDIO_DDK_INVALID_PARAMETER;
    }
    dev->capture.RequestStop();
    int32_t ret = CheckDeviceConnection(dev);
    if (ret == AUDIO_DDK_SUCCESS) {
        ret = TransToDdkErrCode(g_ddk->StopCapture(dev->impl), __func__);
    }
    if (ret == AUDIO_DDK_SUCCESS || (dev->connection != nullptr && dev->connection->remoteDied.load())) {
        dev->capture.FinishStop();
    }
    return ret;
}

#ifdef AUDIO_DDK_PCM_TRACE
// 按统一算法计算各 IPC 与数据边界的 PCM 前缀摘要，用于核对数据传递。
struct AudioPcmPrefix {
    uint32_t digest = 0;
    uint32_t nonzero = 0;
    char hex[49] = {0};
};

static uint32_t UpdatePcmDigest(uint32_t state, const uint8_t* data, size_t length)
{
    for (size_t i = 0; i < length; i++) {
        state = static_cast<uint32_t>(((static_cast<uint64_t>(state) * 16777619) ^ data[i]) & 0xFFFFFFFFULL);
    }
    return state;
}

static AudioPcmPrefix GetPcmPrefix(const uint8_t* data, size_t length)
{
    AudioPcmPrefix result;
    if (data == nullptr) return result;
    const size_t count = std::min<size_t>(length, 64);
    result.digest = UpdatePcmDigest(2166136261U, data, count);
    for (size_t i = 0; i < count; i++) {
        if (data[i] != 0) ++result.nonzero;
        if (i < 16) {
            static const char digits[] = "0123456789ABCDEF";
            result.hex[i * 3] = digits[data[i] >> 4];
            result.hex[i * 3 + 1] = digits[data[i] & 0x0F];
            result.hex[i * 3 + 2] = ' ';
        }
    }
    return result;
}
#endif

int32_t OH_AudioDdk_Write(Audio_Device* dev, const uint8_t* data, uint32_t length, uint32_t* bytesWritten)
{
    if (dev == nullptr || data == nullptr || bytesWritten == nullptr) {
        EDM_LOGE(MODULE_AUDIO_DDK, "param is null");
        return AUDIO_DDK_INVALID_PARAMETER;
    }
    if (length == 0) {
        EDM_LOGE(MODULE_AUDIO_DDK, "length is 0");
        return AUDIO_DDK_INVALID_PARAMETER;
    }

    *bytesWritten = 0;
    uint32_t copyLen = std::min(length, MAX_WRITE_SIZE);
    std::vector<uint8_t> hdiData;
    hdiData.assign(data, data + copyLen);
    int32_t writtenLen = 0;
    int32_t result = CheckConnection(dev->connection);
    if (result != AUDIO_DDK_SUCCESS) {
        return result;
    }
#ifdef AUDIO_DDK_PCM_TRACE
    const uint64_t traceSeq = dev->pcmTraceWrites.fetch_add(1);
    if (traceSeq < 3) {
        const auto original = GetPcmPrefix(data, copyLen);
        const auto copied = GetPcmPrefix(hdiData.data(), hdiData.size());
        EDM_LOGI(MODULE_AUDIO_DDK, "AudioPcmTrace capi-send bus=%{public}u addr=%{public}u "
            "seq=%{public}llu requested=%{public}u copied=%{public}u digest64=0x%{public}08X "
            "copyDigest64=0x%{public}08X nonzero64=%{public}u head16=%{public}s",
            dev->impl.busNum, dev->impl.devAddr, static_cast<unsigned long long>(traceSeq),
            length, copyLen, original.digest, copied.digest, original.nonzero, original.hex);
    }
#endif
    result = TransToDdkErrCode(g_ddk->Write(dev->impl, hdiData, length, writtenLen), __func__);
#ifdef AUDIO_DDK_PCM_TRACE
    if (traceSeq < 3 || result != AUDIO_DDK_SUCCESS) {
        EDM_LOGI(MODULE_AUDIO_DDK, "AudioPcmTrace capi-result bus=%{public}u addr=%{public}u "
            "seq=%{public}llu ret=%{public}d accepted=%{public}d",
            dev->impl.busNum, dev->impl.devAddr, static_cast<unsigned long long>(traceSeq), result, writtenLen);
    }
#endif
    if (result != AUDIO_DDK_SUCCESS) {
        return result;
    }
    if (writtenLen < 0 || static_cast<uint32_t>(writtenLen) > copyLen) {
        EDM_LOGE(MODULE_AUDIO_DDK, "written length=%{public}d is invalid", writtenLen);
        return AUDIO_DDK_SERVICE_ERROR;
    }
    *bytesWritten = static_cast<uint32_t>(writtenLen);
    return AUDIO_DDK_SUCCESS;
}

int32_t OH_AudioDdk_Read(Audio_Device* dev, uint8_t* data, uint32_t length, uint32_t* bytesRead, bool* overflow)
{
    if (dev == nullptr || data == nullptr || bytesRead == nullptr || overflow == nullptr) {
        EDM_LOGE(MODULE_AUDIO_DDK, "param is null");
        return AUDIO_DDK_INVALID_PARAMETER;
    }
    if (length == 0) {
        EDM_LOGE(MODULE_AUDIO_DDK, "length is 0");
        return AUDIO_DDK_INVALID_PARAMETER;
    }
    *bytesRead = 0;
    *overflow = false;

    std::vector<uint8_t> hdiData;
    int32_t readLen = 0;
    bool hdiOverflow = false;
    int32_t result = CheckConnection(dev->connection);
    if (result != AUDIO_DDK_SUCCESS) {
        return result;
    }
    if (dev->capture.ReadPending(data, length, *bytesRead, *overflow)) {
        return AUDIO_DDK_SUCCESS;
    }
    result = TransToDdkErrCode(g_ddk->Read(dev->impl, hdiData, length, readLen, hdiOverflow), __func__);
    if (result != AUDIO_DDK_SUCCESS) {
        return result;
    }
    if (readLen < 0 || static_cast<uint32_t>(readLen) > length ||
        static_cast<size_t>(readLen) > hdiData.size()) {
        EDM_LOGE(MODULE_AUDIO_DDK, "read length=%{public}d is invalid", readLen);
        return AUDIO_DDK_SERVICE_ERROR;
    }
    if (readLen > 0) {
        errno_t err = memcpy_s(data, length, hdiData.data(), static_cast<size_t>(readLen));
        if (err != EOK) {
            EDM_LOGE(MODULE_AUDIO_DDK, "memcpy_s failed");
            return AUDIO_DDK_MEMORY_ERROR;
        }
    }
    *bytesRead = static_cast<uint32_t>(readLen);
    *overflow = hdiOverflow;
    return AUDIO_DDK_SUCCESS;
}

int32_t OH_AudioDdk_SetVolume(Audio_Device* dev, uint8_t direction, uint8_t channel, int16_t volume)
{
    if (dev == nullptr || direction > 1) {
        return AUDIO_DDK_INVALID_PARAMETER;
    }
    int32_t result = CheckDeviceConnection(dev);
    if (result != AUDIO_DDK_SUCCESS) {
        return result;
    }
    return TransToDdkErrCode(g_ddk->SetVolume(dev->impl, direction, channel, volume), __func__);
}

int32_t OH_AudioDdk_GetVolume(Audio_Device* dev, uint8_t direction, uint8_t channel, int16_t* volume)
{
    if (dev == nullptr || volume == nullptr || direction > 1) {
        EDM_LOGE(MODULE_AUDIO_DDK, "param is null or direction is invalid");
        return AUDIO_DDK_INVALID_PARAMETER;
    }
    int32_t result = CheckConnection(dev->connection);
    if (result != AUDIO_DDK_SUCCESS) {
        return result;
    }
    int16_t value = 0;
    result = TransToDdkErrCode(g_ddk->GetVolume(dev->impl, direction, channel, value), __func__);
    if (result == AUDIO_DDK_SUCCESS) {
        *volume = value;
    }
    return result;
}

int32_t OH_AudioDdk_SetMute(Audio_Device* dev, uint8_t direction, uint8_t channel, bool mute)
{
    if (dev == nullptr || direction > 1) {
        return AUDIO_DDK_INVALID_PARAMETER;
    }
    int32_t result = CheckDeviceConnection(dev);
    if (result != AUDIO_DDK_SUCCESS) {
        return result;
    }
    return TransToDdkErrCode(g_ddk->SetMute(dev->impl, direction, channel, mute), __func__);
}

int32_t OH_AudioDdk_GetMute(Audio_Device* dev, uint8_t direction, uint8_t channel, bool* mute)
{
    if (dev == nullptr || mute == nullptr || direction > 1) {
        EDM_LOGE(MODULE_AUDIO_DDK, "param is null or direction is invalid");
        return AUDIO_DDK_INVALID_PARAMETER;
    }
    int32_t result = CheckConnection(dev->connection);
    if (result != AUDIO_DDK_SUCCESS) {
        return result;
    }
    bool value = false;
    result = TransToDdkErrCode(g_ddk->GetMute(dev->impl, direction, channel, value), __func__);
    if (result == AUDIO_DDK_SUCCESS) {
        *mute = value;
    }
    return result;
}

int32_t OH_AudioDdk_GetVolumeRange(Audio_Device* dev, uint8_t direction, uint8_t channel, AudioVolumeRange* range)
{
    if (dev == nullptr || range == nullptr || direction > 1) {
        return AUDIO_DDK_INVALID_PARAMETER;
    }
    int32_t result = CheckConnection(dev->connection);
    if (result != AUDIO_DDK_SUCCESS) {
        return result;
    }
    OHOS::HDI::Usb::AudioDdk::V1_0::AudioVolumeRange hdiRange{};
    result = TransToDdkErrCode(g_ddk->GetVolumeRange(dev->impl, direction, channel, hdiRange), __func__);
    if (result != AUDIO_DDK_SUCCESS) {
        return result;
    }
    range->min = hdiRange.min;
    range->max = hdiRange.max;
    range->step = hdiRange.step;
    return AUDIO_DDK_SUCCESS;
}

int32_t OH_AudioDdk_GetControlCapabilities(
    Audio_Device* dev, uint8_t direction, uint8_t channel, AudioControlCapabilities* capabilities)
{
    if (dev == nullptr || capabilities == nullptr || direction > 1) {
        return AUDIO_DDK_INVALID_PARAMETER;
    }
    int32_t result = CheckConnection(dev->connection);
    if (result != AUDIO_DDK_SUCCESS) {
        return result;
    }
    OHOS::HDI::Usb::AudioDdk::V1_0::AudioControlCapabilities hdiCaps{};
    result = TransToDdkErrCode(g_ddk->GetControlCapabilities(dev->impl, direction, channel, hdiCaps),
        __func__);
    if (result != AUDIO_DDK_SUCCESS) {
        return result;
    }
    capabilities->volumeReadable = hdiCaps.volumeReadable;
    capabilities->volumeWritable = hdiCaps.volumeWritable;
    capabilities->muteReadable = hdiCaps.muteReadable;
    capabilities->muteWritable = hdiCaps.muteWritable;
    return AUDIO_DDK_SUCCESS;
}

int32_t OH_AudioDdk_Drain(Audio_Device* dev, uint8_t direction)
{
    if (dev == nullptr || direction > 1) {
        return AUDIO_DDK_INVALID_PARAMETER;
    }
    int32_t ret = CheckDeviceConnection(dev);
    if (ret != AUDIO_DDK_SUCCESS) {
        return ret;
    }
    ret = TransToDdkErrCode(g_ddk->Drain(dev->impl, direction), __func__);
    if (ret == AUDIO_DDK_SUCCESS && direction == 1) {
        ret = dev->capture.Drain();
    }
    return ret;
}

int32_t OH_AudioDdk_Flush(Audio_Device* dev, uint8_t direction)
{
    if (dev == nullptr || direction > 1) {
        return AUDIO_DDK_INVALID_PARAMETER;
    }
    int32_t ret = CheckDeviceConnection(dev);
    if (ret != AUDIO_DDK_SUCCESS) {
        return ret;
    }
    if (direction == 1) {
        dev->capture.PauseDelivery();
    }
    ret = TransToDdkErrCode(g_ddk->Flush(dev->impl, direction), __func__);
    if (direction == 1) {
        dev->capture.FinishFlush(ret == AUDIO_DDK_SUCCESS);
    } else if (ret == AUDIO_DDK_SUCCESS) {
        dev->pcmTraceWrites = 0;
    }
    return ret;
}

int32_t OH_AudioDdk_SendVendorRequest(Audio_Device* dev, uint8_t requestType, uint8_t request, uint16_t value,
    uint16_t index, uint8_t* data, uint32_t length, uint32_t* transferred)
{
    bool isIn = (requestType & USB_DIR_IN) != 0;
    EDM_LOGI(MODULE_AUDIO_DDK,
        "OH_AudioDdk_SendVendorRequest: dir=%{public}s requestType=0x%{public}02X, "
        "request=0x%{public}02X, value=0x%{public}04X, index=0x%{public}04X, length=%{public}u",
        isIn ? "IN" : "OUT", requestType, request, value, index, length);

    if (dev == nullptr) {
        EDM_LOGE(MODULE_AUDIO_DDK, "param is null");
        return AUDIO_DDK_INVALID_PARAMETER;
    }
    if (data == nullptr && length > 0) {
        EDM_LOGE(MODULE_AUDIO_DDK, "data is null but length=%{public}u", length);
        return AUDIO_DDK_INVALID_PARAMETER;
    }
    if (length > MAX_CONTROL_TRANSFER_SIZE) {
        EDM_LOGE(MODULE_AUDIO_DDK, "length=%{public}u exceeds control transfer limit %{public}u",
            length, MAX_CONTROL_TRANSFER_SIZE);
        return AUDIO_DDK_INVALID_PARAMETER;
    }

    // 输入 data 保存 OUT 请求载荷；纯 IN 请求使用空输入数组。
    std::vector<uint8_t> hdiData;
    if (!isIn && data != nullptr && length > 0) {
        hdiData.assign(data, data + length);
    }

    // 输出 rxData 为 IN 请求的设备响应缓冲区。
    std::vector<uint8_t> rxData;
    uint32_t hdiTransferred = 0;
    int32_t result = CheckConnection(dev->connection);
    if (result != AUDIO_DDK_SUCCESS) {
        return result;
    }
    result = TransToDdkErrCode(g_ddk->SendVendorRequest(dev->impl, requestType, request,
        value, index, hdiData, length, rxData, hdiTransferred), __func__);
    if (result != AUDIO_DDK_SUCCESS) {
        if (transferred != nullptr) {
            *transferred = 0;
        }
        return result;
    }
    if (isIn) {
        if (hdiTransferred > length || hdiTransferred > rxData.size()) {
            EDM_LOGE(MODULE_AUDIO_DDK, "IN response length=%{public}u is invalid", hdiTransferred);
            if (transferred != nullptr) {
                *transferred = 0;
            }
            return AUDIO_DDK_SERVICE_ERROR;
        }
        if (hdiTransferred > 0) {
            errno_t err = memcpy_s(data, length, rxData.data(), hdiTransferred);
            if (err != EOK) {
                EDM_LOGE(MODULE_AUDIO_DDK, "copy IN response failed");
                if (transferred != nullptr) {
                    *transferred = 0;
                }
                return AUDIO_DDK_MEMORY_ERROR;
            }
        }
    }
    if (transferred != nullptr) {
        *transferred = hdiTransferred;
    }
    return AUDIO_DDK_SUCCESS;
}

int32_t OH_AudioDdk_GetConfigParamsList(Audio_Device* dev, AudioParamsInfo* list, uint32_t* count)
{
    EDM_LOGI(MODULE_AUDIO_DDK, "OH_AudioDdk_GetConfigParamsList: enter");
    if (dev == nullptr || count == nullptr || (list == nullptr && *count != 0)) {
        EDM_LOGE(MODULE_AUDIO_DDK, "param is null");
        return AUDIO_DDK_INVALID_PARAMETER;
    }
    int32_t result = CheckConnection(dev->connection);
    if (result != AUDIO_DDK_SUCCESS) {
        return result;
    }

    std::vector<OHOS::HDI::Usb::AudioDdk::V1_0::AudioParamsInfo> hdiList;
    result = TransToDdkErrCode(g_ddk->GetParams(dev->impl, hdiList), __func__);
    if (result != AUDIO_DDK_SUCCESS) {
        return result;
    }
    if (hdiList.size() > UINT32_MAX) {
        return AUDIO_DDK_MEMORY_ERROR;
    }
    const uint32_t required = static_cast<uint32_t>(hdiList.size());
    const uint32_t capacity = *count;
    *count = required;
    if (list == nullptr) {
        return AUDIO_DDK_SUCCESS;
    }
    if (capacity < required) {
        return AUDIO_DDK_BUFFER_TOO_SMALL;
    }
    for (uint32_t i = 0; i < required; i++) {
        list[i].sampleRate = hdiList[i].sampleRate;
        list[i].channels = hdiList[i].channels;
        list[i].format = static_cast<AudioPcmFormat>(hdiList[i].format);
        list[i].direction = hdiList[i].direction;
        list[i].endpoint = hdiList[i].endpoint;
        list[i].maxPacketSize = hdiList[i].maxPacketSize;
    }
    EDM_LOGI(MODULE_AUDIO_DDK, "OH_AudioDdk_GetConfigParamsList: success, count=%{public}u", required);
    return AUDIO_DDK_SUCCESS;
}

int32_t OH_AudioDdk_SetConfigParams(Audio_Device* dev, const AudioParamsInfo* params)
{
    if (dev == nullptr || params == nullptr) {
        EDM_LOGE(MODULE_AUDIO_DDK, "param is null");
        return AUDIO_DDK_INVALID_PARAMETER;
    }
    if (params->direction > 1 || params->sampleRate == 0 || params->channels == 0 ||
        params->channels > 8 || params->format < AUDIO_PCM_S8 || params->format > AUDIO_PCM_32 ||
        params->endpoint == 0) {
        EDM_LOGE(MODULE_AUDIO_DDK, "invalid audio configuration");
        return AUDIO_DDK_INVALID_PARAMETER;
    }
    int32_t result = CheckConnection(dev->connection);
    if (result != AUDIO_DDK_SUCCESS) {
        return result;
    }

    OHOS::HDI::Usb::AudioDdk::V1_0::AudioParamsInfo hdiParams{};
    hdiParams.sampleRate = params->sampleRate;
    hdiParams.channels = params->channels;
    hdiParams.format = static_cast<OHOS::HDI::Usb::AudioDdk::V1_0::AudioPcmFormat>(params->format);
    hdiParams.direction = params->direction;
    hdiParams.endpoint = params->endpoint;
    hdiParams.maxPacketSize = 0;
    result = TransToDdkErrCode(g_ddk->SetParams(dev->impl, hdiParams), __func__);
    if (result == AUDIO_DDK_SUCCESS && params->direction == 1) {
        const uint32_t sampleBytes[] = {1, 1, 2, 3, 4, 4};
        dev->capture.SetFrameBytes(sampleBytes[params->format] * params->channels);
    }
    return result;
}

int32_t OH_AudioDdk_GetClockSources(Audio_Device* dev, AudioClockSourceInfo* clockSources, uint32_t* count)
{
    if (dev == nullptr || count == nullptr || (clockSources == nullptr && *count != 0)) {
        EDM_LOGE(MODULE_AUDIO_DDK, "param is null");
        return AUDIO_DDK_INVALID_PARAMETER;
    }
    int32_t result = CheckConnection(dev->connection);
    if (result != AUDIO_DDK_SUCCESS) {
        return result;
    }

    std::vector<OHOS::HDI::Usb::AudioDdk::V1_0::AudioClockSourceInfo> hdiList;
    result = TransToDdkErrCode(g_ddk->GetClockSources(dev->impl, hdiList), __func__);
    if (result != AUDIO_DDK_SUCCESS) {
        return result;
    }
    if (hdiList.size() > UINT32_MAX) {
        return AUDIO_DDK_MEMORY_ERROR;
    }
    const uint32_t required = static_cast<uint32_t>(hdiList.size());
    const uint32_t capacity = *count;
    *count = required;
    if (clockSources == nullptr) {
        return AUDIO_DDK_SUCCESS;
    }
    if (capacity < required) {
        return AUDIO_DDK_BUFFER_TOO_SMALL;
    }
    for (uint32_t i = 0; i < required; i++) {
        clockSources[i].clockId = hdiList[i].clockId;
        clockSources[i].controls = hdiList[i].controls;
        if (!hdiList[i].clockName.empty()) {
            size_t nameLen = std::min(hdiList[i].clockName.size(), sizeof(clockSources[i].clockName) - 1);
            memcpy(clockSources[i].clockName, hdiList[i].clockName.data(), nameLen);
            clockSources[i].clockName[nameLen] = '\0';
        } else {
            clockSources[i].clockName[0] = '\0';
        }
    }
    return AUDIO_DDK_SUCCESS;
}

int32_t OH_AudioDdk_SetClockSource(Audio_Device* dev, uint8_t clockId)
{
    int32_t result = CheckDeviceConnection(dev);
    if (result != AUDIO_DDK_SUCCESS) {
        return result;
    }
    return TransToDdkErrCode(g_ddk->SetClockSource(dev->impl, clockId), __func__);
}

#else

int32_t OH_AudioDdk_Init(void) { return AUDIO_DDK_INVALID_OPERATION; }

int32_t OH_AudioDdk_Release(void) { return AUDIO_DDK_INVALID_OPERATION; }

int32_t OH_AudioDdk_Open(uint64_t, uint8_t, Audio_Device**) { return AUDIO_DDK_INVALID_OPERATION; }

int32_t OH_AudioDdk_Close(Audio_Device**) { return AUDIO_DDK_INVALID_OPERATION; }

int32_t OH_AudioDdk_StartPlay(Audio_Device*) { return AUDIO_DDK_INVALID_OPERATION; }

int32_t OH_AudioDdk_StopPlay(Audio_Device*) { return AUDIO_DDK_INVALID_OPERATION; }

int32_t OH_AudioDdk_StartCapture(Audio_Device*, AudioCaptureCallback, AudioCaptureErrorCallback)
{
    return AUDIO_DDK_INVALID_OPERATION;
}

int32_t OH_AudioDdk_StopCapture(Audio_Device*) { return AUDIO_DDK_INVALID_OPERATION; }

int32_t OH_AudioDdk_Write(Audio_Device*, const uint8_t*, uint32_t, uint32_t*) { return AUDIO_DDK_INVALID_OPERATION; }

int32_t OH_AudioDdk_Read(Audio_Device*, uint8_t*, uint32_t, uint32_t*, bool*) { return AUDIO_DDK_INVALID_OPERATION; }

int32_t OH_AudioDdk_SetVolume(Audio_Device*, uint8_t, uint8_t, int16_t) { return AUDIO_DDK_INVALID_OPERATION; }

int32_t OH_AudioDdk_GetVolume(Audio_Device*, uint8_t, uint8_t, int16_t*) { return AUDIO_DDK_INVALID_OPERATION; }

int32_t OH_AudioDdk_SetMute(Audio_Device*, uint8_t, uint8_t, bool) { return AUDIO_DDK_INVALID_OPERATION; }

int32_t OH_AudioDdk_GetMute(Audio_Device*, uint8_t, uint8_t, bool*) { return AUDIO_DDK_INVALID_OPERATION; }

int32_t OH_AudioDdk_GetVolumeRange(Audio_Device*, uint8_t, uint8_t, AudioVolumeRange*)
{
    return AUDIO_DDK_INVALID_OPERATION;
}

int32_t OH_AudioDdk_GetControlCapabilities(Audio_Device*, uint8_t, uint8_t, AudioControlCapabilities*)
{
    return AUDIO_DDK_INVALID_OPERATION;
}

int32_t OH_AudioDdk_Drain(Audio_Device*, uint8_t) { return AUDIO_DDK_INVALID_OPERATION; }

int32_t OH_AudioDdk_Flush(Audio_Device*, uint8_t) { return AUDIO_DDK_INVALID_OPERATION; }

int32_t OH_AudioDdk_SendVendorRequest(
    Audio_Device*, uint8_t, uint8_t, uint16_t, uint16_t, uint8_t*, uint32_t, uint32_t*)
{
    return AUDIO_DDK_INVALID_OPERATION;
}

int32_t OH_AudioDdk_GetConfigParamsList(Audio_Device*, AudioParamsInfo*, uint32_t*)
{
    return AUDIO_DDK_INVALID_OPERATION;
}

int32_t OH_AudioDdk_SetConfigParams(Audio_Device*, const AudioParamsInfo*) { return AUDIO_DDK_INVALID_OPERATION; }

int32_t OH_AudioDdk_GetClockSources(Audio_Device*, AudioClockSourceInfo*, uint32_t*)
{
    return AUDIO_DDK_INVALID_OPERATION;
}

int32_t OH_AudioDdk_SetClockSource(Audio_Device*, uint8_t) { return AUDIO_DDK_INVALID_OPERATION; }

#endif // ENABLE_EXTERNAL_DEVICE_DDK_SERVICE
