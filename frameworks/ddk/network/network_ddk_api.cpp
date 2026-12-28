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

#include "network_ddk_api.h"
#include "network_ddk_types.h"

#ifdef ENABLE_EXTERNAL_DEVICE_DDK_SERVICE
#include <algorithm>
#include <atomic>
#include <cerrno>
#include <condition_variable>
#include <cstring>
#include <hdf_log.h>
#include <iproxy_broker.h>
#include <memory>
#include <mutex>
#include <pthread.h>
#include <securec.h>
#include <utility>
#include <vector>

#include "v1_0/inetwork_peripheral_ddk.h"
#include "edm_errors.h"
#include "hilog_wrapper.h"
#include "ipc_error_code.h"

using namespace OHOS;
using namespace OHOS::ExternalDeviceManager;

using OHOS::HDI::Usb::NetworkDdk::V1_0::INetworkPeripheralDdk;
using OHOS::HDI::Usb::NetworkDdk::V1_0::NetworkDdkDevice;

// 保存死亡监听的远端对象与接收者，解绑在全局锁外执行。
struct DeathRecipientRegistration {
    sptr<IRemoteObject> remote;
    sptr<IRemoteObject::DeathRecipient> recipient;
};

// 服务死亡时通过原连接唤醒暂停中的接收线程。
struct NetworkSignal {
    std::mutex mutex;
    std::condition_variable changed;
};

// 保存本次服务连接的身份及存续状态，设备句柄持有对应连接。
struct NetworkConnection {
    std::atomic<bool> remoteDied{false};
    DeathRecipientRegistration registration;
    std::vector<NetworkSignal*> listeners; // 由 g_mutex 保护，在线程收尾时移除。
};

class NetworkDdkDeathRecipient : public IRemoteObject::DeathRecipient {
public:
    explicit NetworkDdkDeathRecipient(const std::shared_ptr<NetworkConnection>& connection) :
        connection_(connection)
    {
    }

    void OnRemoteDied(const wptr<IRemoteObject>& object) override;

private:
    std::weak_ptr<NetworkConnection> connection_;
};

namespace {
constexpr uint32_t MAX_MULTICAST_ENTRIES = 64;
constexpr uint32_t MAX_CONTROL_TRANSFER_LEN = 65535;
constexpr uint32_t MAC_ADDRESS_LENGTH = 6;
constexpr uint32_t ETHERNET_HEADER_LENGTH = 14;
constexpr uint8_t USB_DIR_IN = 0x80;

std::mutex g_mutex;
sptr<INetworkPeripheralDdk> g_ddk;
std::shared_ptr<NetworkConnection> g_connection;

void RemoveDeathRecipient(const DeathRecipientRegistration& registration)
{
    if (registration.remote != nullptr && registration.recipient != nullptr) {
        registration.remote->RemoveDeathRecipient(registration.recipient);
    }
}

// 校验句柄所属服务连接，按连接状态返回可访问性结果。
int32_t CheckConnection(const std::shared_ptr<NetworkConnection>& connection)
{
    if (connection != nullptr && connection->remoteDied.load()) {
        return OH_NETWORK_DDK_SERVICE_ERROR;
    }
    if (g_ddk == nullptr || connection == nullptr) {
        return OH_NETWORK_DDK_INIT_ERROR;
    }
    return connection == g_connection ? OH_NETWORK_DDK_SUCCESS : OH_NETWORK_DDK_SERVICE_ERROR;
}
} // 命名空间

static int32_t TransToDdkErrCode(int32_t ret);

namespace NetHdi = OHOS::HDI::Usb::NetworkDdk::V1_0;
constexpr size_t RX_BATCH_BYTES = 65536;
constexpr size_t RX_BATCH_FRAMES = 32;

enum class SubscriptionState {
    UNREGISTERED,
    REGISTERED,
    FAILED,
    UNSUBSCRIBE_PENDING,
};

// HDI 传输异常统一交付服务通信错误，保留服务端返回的业务错误。
static int32_t SubscriptionResult(int32_t result)
{
    int32_t code = TransToDdkErrCode(result);
    if (code == OH_NETWORK_DDK_SUCCESS || code == OH_NETWORK_DDK_INVALID_PARAMETER ||
        (code >= OH_NETWORK_DDK_INIT_ERROR && code <= OH_NETWORK_DDK_NO_PERM)) {
        return code;
    }
    return OH_NETWORK_DDK_SERVICE_ERROR;
}

// 同一设备的两类订阅分别持有工作线程、等待条件和回调上下文。
class NetworkSubscription {
public:
    explicit NetworkSubscription(bool rx) :
        rx_(rx)
    {
    }

    ~NetworkSubscription()
    {
        Cancel();
        Finish();
    }

    int32_t Subscribe(const NetworkDdkDevice& device,
                      const std::shared_ptr<NetworkConnection>& connection,
                      NetworkRxCallback rx,
                      NetworkLinkCallback link,
                      NetworkErrorCallback error,
                      void* ctx)
    {
        if (state_ != SubscriptionState::UNREGISTERED) {
            return OH_NETWORK_DDK_DEVICE_BUSY;
        }
        int32_t ret = CheckConnection(connection);
        if (ret != OH_NETWORK_DDK_SUCCESS) {
            return ret;
        }
        device_ = device;
        connection_ = connection;
        proxy_ = g_ddk;
        rxCallback_ = rx;
        linkCallback_ = link;
        errorCallback_ = error;
        ctx_ = ctx;
        int32_t prepareResult = Prepare();
        if (prepareResult != OH_NETWORK_DDK_SUCCESS) {
            Finish();
            return prepareResult;
        }
        bool running = true;
        ret = SubscriptionResult(rx_ ? proxy_->SubscribeRx(device_, running) : proxy_->SubscribeLink(device_));
        if (ret != OH_NETWORK_DDK_SUCCESS) {
            Cancel();
            Finish();
            if (ret == OH_NETWORK_DDK_SERVICE_ERROR) {
                state_ = SubscriptionState::UNSUBSCRIBE_PENDING;
            }
            return ret;
        }
        {
            std::lock_guard<std::mutex> lock(signal_.mutex);
            state_ = SubscriptionState::REGISTERED;
            paused_ = !running;
            ready_ = true;
        }
        signal_.changed.notify_all();
        return OH_NETWORK_DDK_SUCCESS;
    }

    // 在途读取返回后线程自行退出，远端结果未确认时仅保留待注销状态。
    int32_t Unsubscribe(const NetworkDdkDevice& device, const std::shared_ptr<NetworkConnection>& connection)
    {
        if (state_ == SubscriptionState::UNREGISTERED) {
            return OH_NETWORK_DDK_SUCCESS;
        }
        Cancel();
        int32_t ret = CheckConnection(connection);
        if (ret == OH_NETWORK_DDK_SUCCESS) {
            ret = SubscriptionResult(rx_ ? g_ddk->UnsubscribeRx(device) : g_ddk->UnsubscribeLink(device));
        }
        Finish();
        if (connection && connection->remoteDied.load()) {
            ret = OH_NETWORK_DDK_SUCCESS;
        }
        state_ =
            ret == OH_NETWORK_DDK_SUCCESS ? SubscriptionState::UNREGISTERED : SubscriptionState::UNSUBSCRIBE_PENDING;
        return ret;
    }

    void Resume()
    {
        std::lock_guard<std::mutex> lock(signal_.mutex);
        paused_ = false;
        signal_.changed.notify_all();
    }

    void Pause()
    {
        std::lock_guard<std::mutex> lock(signal_.mutex);
        paused_ = true;
    }

    void WaitIdle()
    {
        std::unique_lock<std::mutex> lock(signal_.mutex);
        signal_.changed.wait(lock, [this] { return !busy_; });
    }

private:
    // 完成本地分配后再请求订阅，线程收到确认前保持休眠。
    int32_t Prepare()
    {
        quit_ = false;
        ready_ = false;
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            connection_->listeners.push_back(&signal_);
        }
        const int error = pthread_create(
            &worker_, nullptr,
            [](void* context) -> void* {
                static_cast<NetworkSubscription*>(context)->Run();
                return nullptr;
            },
            this);
        if (error != 0) {
            return error == ENOMEM ? OH_NETWORK_DDK_MEMORY_ERROR : OH_NETWORK_DDK_IO_ERROR;
        }
        workerCreated_ = true;
        return OH_NETWORK_DDK_SUCCESS;
    }

    void Cancel()
    {
        std::lock_guard<std::mutex> lock(signal_.mutex);
        quit_ = true;
        signal_.changed.notify_all();
    }

    void Finish()
    {
        if (workerCreated_) {
            pthread_join(worker_, nullptr);
            workerCreated_ = false;
        }
        if (connection_) {
            std::lock_guard<std::mutex> lock(g_mutex);
            auto& listeners = connection_->listeners;
            listeners.erase(std::remove(listeners.begin(), listeners.end(), &signal_), listeners.end());
        }
        connection_.reset();
        proxy_ = nullptr;
        rxCallback_ = nullptr;
        linkCallback_ = nullptr;
        errorCallback_ = nullptr;
        ctx_ = nullptr;
        std::vector<uint8_t>().swap(data_);
        std::vector<uint32_t>().swap(lengths_);
    }

    bool ValidBatch() const
    {
        if (data_.size() > RX_BATCH_BYTES || lengths_.empty() || lengths_.size() > RX_BATCH_FRAMES) {
            return false;
        }
        size_t remaining = data_.size();
        for (uint32_t length : lengths_) {
            if (length == 0 || length > remaining) {
                return false;
            }
            remaining -= length;
        }
        return remaining == 0;
    }

    // 每帧交付前检查暂停与注销，回调期间允许其他线程发起控制操作。
    void DeliverFrames(std::unique_lock<std::mutex>& lock)
    {
        size_t offset = 0;
        for (uint32_t length : lengths_) {
            if (quit_ || paused_ || connection_->remoteDied.load()) {
                return;
            }
            lock.unlock();
            rxCallback_(ctx_, data_.data() + offset, length);
            lock.lock();
            offset += length;
        }
    }

    int32_t Read(uint32_t& state)
    {
        if (rx_) {
            data_.clear();
            lengths_.clear();
            return SubscriptionResult(proxy_->ReadRxWait(device_, data_, lengths_, state));
        }
        return SubscriptionResult(proxy_->ReadLinkWait(device_, event_, info_, state));
    }

    // 监听终止是有效的设备事件，交付一次后结束当前线程。
    bool Deliver(std::unique_lock<std::mutex>& lock, uint32_t state, int32_t& result)
    {
        if (state == NetHdi::NETWORK_READ_CONTINUE) {
            return true;
        }
        if (state == NetHdi::NETWORK_READ_STOPPED && rx_) {
            paused_ = true;
            return true;
        }
        if (state != NetHdi::NETWORK_READ_READY || (rx_ && !ValidBatch()) ||
            (!rx_ && event_ > NETWORK_LINK_EVENT_MONITOR_FAILED)) {
            result = OH_NETWORK_DDK_SERVICE_ERROR;
            return false;
        }
        if (rx_) {
            DeliverFrames(lock);
            return true;
        }
        Network_LinkStateInfo snapshot{static_cast<Network_LinkState>(info_.linkState),
                                       static_cast<Network_LinkMonitorState>(info_.monitorState)};
        lock.unlock();
        linkCallback_(ctx_, static_cast<Network_LinkEventType>(event_), &snapshot);
        lock.lock();
        return event_ != NETWORK_LINK_EVENT_MONITOR_FAILED;
    }

    // 死亡通知和读取失败由同一线程处理，每次有效订阅最多报告一次终止错误。
    void Run()
    {
        std::unique_lock<std::mutex> lock(signal_.mutex);
        while (!quit_) {
            signal_.changed.wait(lock,
                                 [this] { return quit_ || (ready_ && (!paused_ || connection_->remoteDied.load())); });
            if (quit_) {
                break;
            }
            busy_ = true;
            uint32_t state = NetHdi::NETWORK_READ_CONTINUE;
            lock.unlock();
            int32_t result = connection_->remoteDied.load() ? OH_NETWORK_DDK_SERVICE_ERROR : Read(state);
            lock.lock();
            if (connection_->remoteDied.load()) {
                result = OH_NETWORK_DDK_SERVICE_ERROR;
            }
            bool active = !quit_ && result == OH_NETWORK_DDK_SUCCESS && Deliver(lock, state, result);
            if (!active && !quit_) {
                state_ = SubscriptionState::FAILED;
                if (result != OH_NETWORK_DDK_SUCCESS) {
                    lock.unlock();
                    errorCallback_(ctx_, result);
                    lock.lock();
                }
            }
            busy_ = false;
            signal_.changed.notify_all();
            if (!active) {
                break;
            }
        }
    }

    const bool rx_;
    NetworkSignal signal_;
    pthread_t worker_ {};
    bool workerCreated_ = false;
    std::atomic<SubscriptionState> state_{SubscriptionState::UNREGISTERED};
    bool ready_ = false;
    bool paused_ = true;
    bool busy_ = false;
    bool quit_ = false;
    NetworkDdkDevice device_{};
    std::shared_ptr<NetworkConnection> connection_;
    sptr<INetworkPeripheralDdk> proxy_;
    NetworkRxCallback rxCallback_ = nullptr;
    NetworkLinkCallback linkCallback_ = nullptr;
    NetworkErrorCallback errorCallback_ = nullptr;
    void* ctx_ = nullptr;
    std::vector<uint8_t> data_;
    std::vector<uint32_t> lengths_;
    uint32_t event_ = 0;
    NetHdi::NetworkLinkStateInfo info_{};
};


// 客户端私有句柄，仅持有本次服务设备引用、连接身份和应用回调对象。
struct Network_Device {
    OHOS::HDI::Usb::NetworkDdk::V1_0::NetworkDdkDevice impl;
    // 所属服务连接，用于识别句柄是否已随原连接失效。
    std::shared_ptr<NetworkConnection> connection;
    // Open 确定的完整以太网帧工作上限，用于复制前检查发送长度。
    uint32_t maxFrameSize = 0;
    NetworkSubscription link{false};
    NetworkSubscription rx{true};
} __attribute__((aligned(8)));

Network_Device* NewNetworkDevice()
{
    return new (std::nothrow) Network_Device;
}

void DeleteNetworkDevice(Network_Device** dev)
{
    if (*dev != nullptr) {
        delete *dev;
        *dev = nullptr;
    }
}

static int32_t TransToDdkErrCode(int32_t ret)
{
    if (ret == HDF_SUCCESS) {
        return OH_NETWORK_DDK_SUCCESS;
    }
    if (ret >= OH_IPC_ERROR_CODE_BASE && ret <= OH_IPC_ERROR_CODE_MAX) {
        return OH_NETWORK_DDK_SERVICE_ERROR;
    }
    switch (ret) {
        case HDF_ERR_NOT_SUPPORT:
            return OH_NETWORK_DDK_NOT_SUPPORTED;
        case HDF_ERR_TIMEOUT:
            return OH_NETWORK_DDK_TIMEOUT;
        case HDF_ERR_DEVICE_BUSY:
            return OH_NETWORK_DDK_DEVICE_BUSY;
        default:
            return ret;
    }
}

void NetworkDdkDeathRecipient::OnRemoteDied(const wptr<IRemoteObject>& object)
{
    auto connection = connection_.lock();
    if (connection == nullptr) {
        return;
    }
    auto remote = object.promote();
    DeathRecipientRegistration detached;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        auto& registration = connection->registration;
        if (registration.recipient.GetRefPtr() != this || (remote != nullptr && remote != registration.remote)) {
            return;
        }
        connection->remoteDied.store(true);
        for (auto* signal : connection->listeners) {
            std::lock_guard<std::mutex> wake(signal->mutex);
            signal->changed.notify_all();
        }
        // Init 处理尚未完成的连接发布；死亡回调保留代理供在途 IPC 退出。
        if (g_connection == connection) {
            detached = std::exchange(registration, {});
        }
    }
    RemoveDeathRecipient(detached);
}

// 为本次连接安装死亡监听，并返回原有分配及注册结果。
static int32_t RegisterConnectionDeathRecipient(const std::shared_ptr<NetworkConnection>& newConnection,
                                                const sptr<IRemoteObject>& remote)
{
    auto& registration = newConnection->registration;
    registration.remote = remote;
    registration.recipient = new (std::nothrow) NetworkDdkDeathRecipient(newConnection);
    if (registration.recipient == nullptr) {
        return OH_NETWORK_DDK_MEMORY_ERROR;
    }
    if (!registration.remote->AddDeathRecipient(registration.recipient)) {
        EDM_LOGE(MODULE_NETWORK_DDK, "add DeathRecipient failed");
        return OH_NETWORK_DDK_INIT_ERROR;
    }

    return OH_NETWORK_DDK_SUCCESS;
}

// 持有连接发布时摘下的对象，保持到初始化返回前完成释放。
struct ConnectionPublication {
    DeathRecipientRegistration detached;
    sptr<INetworkPeripheralDdk> oldDdk;
    std::shared_ptr<NetworkConnection> oldConnection;
};

// 在全局锁内发布连接，并在锁外解绑原有死亡监听。
static int32_t PublishConnection(sptr<INetworkPeripheralDdk>& proxy,
                                 std::shared_ptr<NetworkConnection>& newConnection,
                                 ConnectionPublication& publication)
{
    auto& registration = newConnection->registration;
    int32_t result;
    auto& detached = publication.detached;
    auto& oldDdk = publication.oldDdk;
    auto& oldConnection = publication.oldConnection;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        if (g_connection != nullptr && CheckConnection(g_connection) == OH_NETWORK_DDK_SUCCESS) {
            // 已有其他调用发布可用连接，保留已发布连接并丢弃本次临时连接。
            detached = std::exchange(registration, {});
            result = OH_NETWORK_DDK_SUCCESS;
        } else if (newConnection->remoteDied.load()) {
            detached = std::exchange(registration, {});
            result = OH_NETWORK_DDK_SERVICE_ERROR;
        } else {
            oldConnection = g_connection;
            if (oldConnection != nullptr) {
                detached = std::exchange(oldConnection->registration, {});
            }
            oldDdk = std::exchange(g_ddk, std::move(proxy));
            g_connection = std::move(newConnection);
            result = OH_NETWORK_DDK_SUCCESS;
        }
    }
    RemoveDeathRecipient(detached);
    (void)oldDdk;
    return result;
}

int32_t OH_Network_Init(void)
{
    EDM_LOGI(MODULE_NETWORK_DDK, "OH_Network_Init enter.");
    auto connection = g_connection;
    int32_t result = CheckConnection(connection);
    if (result == OH_NETWORK_DDK_SUCCESS) {
        return TransToDdkErrCode(g_ddk->Init());
    }

    auto proxy = INetworkPeripheralDdk::Get();
    if (proxy == nullptr) {
        EDM_LOGE(MODULE_NETWORK_DDK, "get network ddk service failed");
        return OH_NETWORK_DDK_INIT_ERROR;
    }
    auto remote = OHOS::HDI::hdi_objcast<INetworkPeripheralDdk>(proxy);
    if (remote == nullptr) {
        EDM_LOGE(MODULE_NETWORK_DDK, "get network ddk remote object failed");
        return OH_NETWORK_DDK_INIT_ERROR;
    }

    result = TransToDdkErrCode(proxy->Init());
    if (result != OH_NETWORK_DDK_SUCCESS) {
        return result;
    }

    std::shared_ptr<NetworkConnection> newConnection(new (std::nothrow) NetworkConnection());
    if (newConnection == nullptr) {
        return OH_NETWORK_DDK_MEMORY_ERROR;
    }
    result = RegisterConnectionDeathRecipient(newConnection, remote);
    if (result != OH_NETWORK_DDK_SUCCESS) {
        return result;
    }
    ConnectionPublication publication;
    result = PublishConnection(proxy, newConnection, publication);
    EDM_LOGI(MODULE_NETWORK_DDK, "OH_Network_Init result=%{public}d", result);
    return result;
}

int32_t OH_Network_Release(void)
{
    EDM_LOGI(MODULE_NETWORK_DDK, "OH_Network_Release enter.");
    auto connection = g_connection;
    if (connection == nullptr) {
        EDM_LOGE(MODULE_NETWORK_DDK, "ddk is null");
        return OH_NETWORK_DDK_INIT_ERROR;
    }

    int32_t result = CheckConnection(connection);
    if (result == OH_NETWORK_DDK_SUCCESS) {
        result = TransToDdkErrCode(g_ddk->Release());
    }

    DeathRecipientRegistration detached;
    sptr<INetworkPeripheralDdk> oldDdk;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        if (g_connection == connection) {
            detached = std::exchange(connection->registration, {});
            oldDdk = std::exchange(g_ddk, {});
            g_connection.reset();
        } else {
            detached = std::exchange(connection->registration, {});
            result = OH_NETWORK_DDK_SERVICE_ERROR;
        }
    }
    RemoveDeathRecipient(detached);
    (void)oldDdk;
    EDM_LOGI(MODULE_NETWORK_DDK, "OH_Network_Release result=%{public}d", result);
    return result;
}

int32_t OH_Network_Open(uint64_t deviceId, Network_Device** dev)
{
    if (dev == nullptr) {
        return OH_NETWORK_DDK_DEVICE_NOT_FOUND;
    }

    std::unique_ptr<Network_Device> device(NewNetworkDevice());
    if (device == nullptr) {
        return OH_NETWORK_DDK_MEMORY_ERROR;
    }
    auto connection = g_connection;
    int32_t ret = CheckConnection(connection);
    if (ret != OH_NETWORK_DDK_SUCCESS) {
        return ret;
    }

    int32_t openResult = g_ddk->Open(deviceId, device->impl, device->maxFrameSize);
    // 代理返回 HDF_ERR_INVALID_PARAM 时，保留设备打开结果待后续收尾确认。
    ret = openResult == HDF_ERR_INVALID_PARAM ? OH_NETWORK_DDK_SERVICE_ERROR : TransToDdkErrCode(openResult);
    if (ret != OH_NETWORK_DDK_SUCCESS) {
        if (ret == OH_NETWORK_DDK_SERVICE_ERROR && CheckConnection(connection) == OH_NETWORK_DDK_SUCCESS) {
            NetworkDdkDevice requested{};
            requested.deviceId = deviceId;
            (void)g_ddk->Close(requested);
        }
        return ret;
    }

    device->connection = connection;
    *dev = device.release();
    return OH_NETWORK_DDK_SUCCESS;
}

int32_t OH_Network_Close(Network_Device** dev)
{
    if (dev == nullptr || *dev == nullptr) {
        return OH_NETWORK_DDK_DEVICE_NOT_FOUND;
    }
    auto connection = (*dev)->connection;
    if (connection != nullptr && connection->remoteDied.load()) {
        DeleteNetworkDevice(dev);
        return OH_NETWORK_DDK_SUCCESS;
    }

    int32_t ret = CheckConnection(connection);
    if (ret != OH_NETWORK_DDK_SUCCESS) {
        return ret;
    }
    ret = TransToDdkErrCode(g_ddk->Close((*dev)->impl));
    if (ret == OH_NETWORK_DDK_SUCCESS || connection->remoteDied.load()) {
        DeleteNetworkDevice(dev);
        return OH_NETWORK_DDK_SUCCESS;
    }
    return ret;
}

int32_t OH_Network_Start(Network_Device* dev)
{
    EDM_LOGI(MODULE_NETWORK_DDK, "OH_Network_Start.");
    if (dev == nullptr) {
        EDM_LOGE(MODULE_NETWORK_DDK, "param is null");
        return OH_NETWORK_DDK_DEVICE_NOT_FOUND;
    }

    int32_t connectionResult = CheckConnection(dev->connection);
    if (connectionResult != OH_NETWORK_DDK_SUCCESS) {
        return connectionResult;
    }
    int32_t ret = TransToDdkErrCode(g_ddk->Start(dev->impl));
    if (ret == OH_NETWORK_DDK_SUCCESS) {
        dev->rx.Resume();
    }
    return ret;
}

int32_t OH_Network_Stop(Network_Device* dev)
{
    EDM_LOGI(MODULE_NETWORK_DDK, "OH_Network_Stop.");
    if (dev == nullptr) {
        EDM_LOGE(MODULE_NETWORK_DDK, "param is null");
        return OH_NETWORK_DDK_DEVICE_NOT_FOUND;
    }

    int32_t connectionResult = CheckConnection(dev->connection);
    if (connectionResult != OH_NETWORK_DDK_SUCCESS) {
        return connectionResult;
    }
    dev->rx.Pause();
    int32_t ret = TransToDdkErrCode(g_ddk->Stop(dev->impl));
    dev->rx.WaitIdle();
    return ret;
}

int32_t OH_Network_GetProtocol(Network_Device* dev, Network_Protocol* protocol)
{
    EDM_LOGI(MODULE_NETWORK_DDK, "OH_Network_GetProtocol.");
    if (dev == nullptr || protocol == nullptr) {
        EDM_LOGE(MODULE_NETWORK_DDK, "param is null");
        return OH_NETWORK_DDK_DEVICE_NOT_FOUND;
    }

    uint32_t proto = 0;
    int32_t connectionResult = CheckConnection(dev->connection);
    if (connectionResult != OH_NETWORK_DDK_SUCCESS) {
        return connectionResult;
    }
    int32_t ret = TransToDdkErrCode(g_ddk->GetProtocol(dev->impl, proto));
    if (ret == OH_NETWORK_DDK_SUCCESS) {
        *protocol = static_cast<Network_Protocol>(proto);
    }
    return ret;
}

int32_t OH_Network_GetDeviceInfo(Network_Device* dev, NetworkDeviceInfo* info)
{
    EDM_LOGI(MODULE_NETWORK_DDK, "OH_Network_GetDeviceInfo.");
    if (dev == nullptr || info == nullptr) {
        EDM_LOGE(MODULE_NETWORK_DDK, "param is null");
        return OH_NETWORK_DDK_DEVICE_NOT_FOUND;
    }

    OHOS::HDI::Usb::NetworkDdk::V1_0::NetworkDeviceInfo hdiInfo;
    int32_t connectionResult = CheckConnection(dev->connection);
    if (connectionResult != OH_NETWORK_DDK_SUCCESS) {
        return connectionResult;
    }
    int32_t ret = TransToDdkErrCode(g_ddk->GetDeviceInfo(dev->impl, hdiInfo));
    if (ret != OH_NETWORK_DDK_SUCCESS) {
        return ret;
    }

    info->vid = hdiInfo.vid;
    info->pid = hdiInfo.pid;
    for (uint32_t i = 0; i < MAC_ADDRESS_LENGTH && i < hdiInfo.mac.size(); i++) {
        info->mac[i] = hdiInfo.mac[i];
    }
    info->controlInterface = hdiInfo.controlInterface;
    info->dataInterface = hdiInfo.dataInterface;
    info->maxFrameSize = hdiInfo.maxFrameSize;
    info->maxSegmentSize = hdiInfo.maxSegmentSize;
    info->protocol = static_cast<Network_Protocol>(hdiInfo.protocol);
    info->capabilities = hdiInfo.capabilities;

    return OH_NETWORK_DDK_SUCCESS;
}

int32_t OH_Network_GetCapabilities(Network_Device* dev, uint32_t* capFlags)
{
    EDM_LOGI(MODULE_NETWORK_DDK, "OH_Network_GetCapabilities.");
    if (dev == nullptr || capFlags == nullptr) {
        EDM_LOGE(MODULE_NETWORK_DDK, "param is null");
        return OH_NETWORK_DDK_DEVICE_NOT_FOUND;
    }

    int32_t connectionResult = CheckConnection(dev->connection);
    if (connectionResult != OH_NETWORK_DDK_SUCCESS) {
        return connectionResult;
    }
    return TransToDdkErrCode(g_ddk->GetCapabilities(dev->impl, *capFlags));
}

int32_t OH_Network_GetMacAddr(Network_Device* dev, uint8_t mac[6])
{
    EDM_LOGI(MODULE_NETWORK_DDK, "OH_Network_GetMacAddr.");
    if (dev == nullptr || mac == nullptr) {
        EDM_LOGE(MODULE_NETWORK_DDK, "param is null");
        return OH_NETWORK_DDK_DEVICE_NOT_FOUND;
    }

    std::vector<uint8_t> macVec;
    int32_t connectionResult = CheckConnection(dev->connection);
    if (connectionResult != OH_NETWORK_DDK_SUCCESS) {
        return connectionResult;
    }
    int32_t ret = TransToDdkErrCode(g_ddk->GetMacAddr(dev->impl, macVec));
    if (ret != OH_NETWORK_DDK_SUCCESS) {
        return ret;
    }

    if (macVec.size() >= MAC_ADDRESS_LENGTH) {
        for (uint32_t i = 0; i < MAC_ADDRESS_LENGTH; i++) {
            mac[i] = macVec[i];
        }
    } else {
        EDM_LOGE(MODULE_NETWORK_DDK, "MAC address size invalid");
        return OH_NETWORK_DDK_IO_ERROR;
    }

    return OH_NETWORK_DDK_SUCCESS;
}

int32_t OH_Network_SetMacAddr(Network_Device* dev, const uint8_t mac[6])
{
    EDM_LOGI(MODULE_NETWORK_DDK, "OH_Network_SetMacAddr.");
    if (dev == nullptr || mac == nullptr) {
        EDM_LOGE(MODULE_NETWORK_DDK, "param is null");
        return OH_NETWORK_DDK_DEVICE_NOT_FOUND;
    }

    std::vector<uint8_t> macVec(mac, mac + MAC_ADDRESS_LENGTH);
    int32_t connectionResult = CheckConnection(dev->connection);
    if (connectionResult != OH_NETWORK_DDK_SUCCESS) {
        return connectionResult;
    }
    return TransToDdkErrCode(g_ddk->SetMacAddr(dev->impl, macVec));
}

int32_t OH_Network_GetMtu(Network_Device* dev, uint32_t* mtu)
{
    EDM_LOGI(MODULE_NETWORK_DDK, "OH_Network_GetMtu.");
    if (dev == nullptr || mtu == nullptr) {
        EDM_LOGE(MODULE_NETWORK_DDK, "param is null");
        return OH_NETWORK_DDK_DEVICE_NOT_FOUND;
    }

    int32_t connectionResult = CheckConnection(dev->connection);
    if (connectionResult != OH_NETWORK_DDK_SUCCESS) {
        return connectionResult;
    }
    return TransToDdkErrCode(g_ddk->GetMtu(dev->impl, *mtu));
}

int32_t OH_Network_GetLinkState(Network_Device* dev, Network_LinkStateInfo* info)
{
    if (dev == nullptr || info == nullptr) {
        return OH_NETWORK_DDK_INVALID_PARAMETER;
    }
    int32_t ret = CheckConnection(dev->connection);
    if (ret != OH_NETWORK_DDK_SUCCESS) {
        return ret;
    }
    OHOS::HDI::Usb::NetworkDdk::V1_0::NetworkLinkStateInfo snapshot{};
    ret = TransToDdkErrCode(g_ddk->GetLinkState(dev->impl, snapshot));
    if (ret == OH_NETWORK_DDK_SUCCESS) {
        info->linkState = static_cast<Network_LinkState>(snapshot.linkState);
        info->monitorState = static_cast<Network_LinkMonitorState>(snapshot.monitorState);
    }
    return ret;
}

int32_t OH_Network_RegisterLinkCallback(Network_Device* dev,
                                        NetworkLinkCallback callback,
                                        NetworkErrorCallback errorCallback,
                                        void* ctx)
{
    if (dev == nullptr) {
        return OH_NETWORK_DDK_DEVICE_NOT_FOUND;
    }
    if ((callback == nullptr) != (errorCallback == nullptr)) {
        return OH_NETWORK_DDK_INVALID_PARAMETER;
    }
    if (callback == nullptr) {
        return dev->link.Unsubscribe(dev->impl, dev->connection);
    }
    return dev->link.Subscribe(dev->impl, dev->connection, nullptr, callback, errorCallback, ctx);
}

int32_t OH_Network_SetPacketFilter(Network_Device* dev, uint16_t filterBitmap)
{
    EDM_LOGI(MODULE_NETWORK_DDK, "OH_Network_SetPacketFilter.");
    if (dev == nullptr) {
        EDM_LOGE(MODULE_NETWORK_DDK, "param is null");
        return OH_NETWORK_DDK_DEVICE_NOT_FOUND;
    }

    int32_t connectionResult = CheckConnection(dev->connection);
    if (connectionResult != OH_NETWORK_DDK_SUCCESS) {
        return connectionResult;
    }
    return TransToDdkErrCode(g_ddk->SetPacketFilter(dev->impl, filterBitmap));
}

int32_t OH_Network_SetMulticastFilter(Network_Device* dev, const uint8_t (*macList)[6], uint32_t count)
{
    EDM_LOGI(MODULE_NETWORK_DDK, "OH_Network_SetMulticastFilter.");
    if (dev == nullptr) {
        EDM_LOGE(MODULE_NETWORK_DDK, "param is null");
        return OH_NETWORK_DDK_DEVICE_NOT_FOUND;
    }
    if (count > 0 && macList == nullptr) {
        EDM_LOGE(MODULE_NETWORK_DDK, "macList is null with non-zero count");
        return OH_NETWORK_DDK_INVALID_PARAMETER;
    }

    if (count > MAX_MULTICAST_ENTRIES) {
        return OH_NETWORK_DDK_INVALID_PARAMETER;
    }
    std::vector<uint8_t> hdiMacList;
    if (count > 0 && macList != nullptr) {
        hdiMacList.resize(count * MAC_ADDRESS_LENGTH);
        for (uint32_t i = 0; i < count; i++) {
            for (uint32_t j = 0; j < MAC_ADDRESS_LENGTH; j++) {
                hdiMacList[i * MAC_ADDRESS_LENGTH + j] = macList[i][j];
            }
        }
    }

    int32_t connectionResult = CheckConnection(dev->connection);
    if (connectionResult != OH_NETWORK_DDK_SUCCESS) {
        return connectionResult;
    }
    return TransToDdkErrCode(g_ddk->SetMulticastFilter(dev->impl, hdiMacList, count));
}

int32_t OH_Network_SetTxTerminationMode(Network_Device* dev, Network_TxTerminationMode mode)
{
    if (dev == nullptr || (mode != NETWORK_TX_TERMINATION_PADDING && mode != NETWORK_TX_TERMINATION_ZLP)) {
        return OH_NETWORK_DDK_INVALID_PARAMETER;
    }
    int32_t ret = CheckConnection(dev->connection);
    return ret == OH_NETWORK_DDK_SUCCESS ?
               TransToDdkErrCode(g_ddk->SetTxTerminationMode(dev->impl, static_cast<uint32_t>(mode))) :
               ret;
}

int32_t OH_Network_Send(Network_Device* dev, const uint8_t* data, uint32_t length, uint32_t* bytesSent)
{
    if (bytesSent != nullptr) {
        *bytesSent = 0;
    }
    if (dev == nullptr || data == nullptr || bytesSent == nullptr || length == 0 ||
        (dev->maxFrameSize != 0 && (length < ETHERNET_HEADER_LENGTH || length > dev->maxFrameSize))) {
        return OH_NETWORK_DDK_INVALID_PARAMETER;
    }
    int32_t ret = CheckConnection(dev->connection);
    if (ret != OH_NETWORK_DDK_SUCCESS) {
        return ret;
    }
    std::vector<uint8_t> hdiData(data, data + length);
    int32_t sent = 0;
    ret = TransToDdkErrCode(g_ddk->Send(dev->impl, hdiData, length, sent));
    if (ret == OH_NETWORK_DDK_SUCCESS) {
        *bytesSent = static_cast<uint32_t>(sent);
        }
        return ret;
}

int32_t OH_Network_RegisterRxCallback(Network_Device* dev,
                                      NetworkRxCallback callback,
                                      NetworkErrorCallback errorCallback,
                                      void* ctx)
{
    if (dev == nullptr) {
        return OH_NETWORK_DDK_DEVICE_NOT_FOUND;
    }
    if ((callback == nullptr) != (errorCallback == nullptr)) {
        return OH_NETWORK_DDK_INVALID_PARAMETER;
    }
    if (callback == nullptr) {
        return dev->rx.Unsubscribe(dev->impl, dev->connection);
    }
    return dev->rx.Subscribe(dev->impl, dev->connection, callback, nullptr, errorCallback, ctx);
}

int32_t OH_Network_GetStats(Network_Device* dev, NetworkStats* stats)
{
    EDM_LOGI(MODULE_NETWORK_DDK, "OH_Network_GetStats.");
    if (dev == nullptr || stats == nullptr) {
        EDM_LOGE(MODULE_NETWORK_DDK, "param is null");
        return OH_NETWORK_DDK_NOT_SUPPORTED;
    }

    OHOS::HDI::Usb::NetworkDdk::V1_0::NetworkStats hdiStats;
    int32_t connectionResult = CheckConnection(dev->connection);
    if (connectionResult != OH_NETWORK_DDK_SUCCESS) {
        return connectionResult;
    }
    int32_t ret = TransToDdkErrCode(g_ddk->GetStats(dev->impl, hdiStats));
    if (ret != OH_NETWORK_DDK_SUCCESS) {
        return ret;
    }

    stats->rxBytes = hdiStats.rxBytes;
    stats->txBytes = hdiStats.txBytes;
    stats->rxPackets = hdiStats.rxPackets;
    stats->txPackets = hdiStats.txPackets;
    stats->rxErrors = hdiStats.rxErrors;
    stats->txErrors = hdiStats.txErrors;
    stats->rxDropped = hdiStats.rxDropped;
    stats->txDropped = hdiStats.txDropped;

    return OH_NETWORK_DDK_SUCCESS;
}

int32_t OH_Network_GetLastError(Network_Device* dev, NetworkErrorDetail* errorDetail)
{
    EDM_LOGI(MODULE_NETWORK_DDK, "OH_Network_GetLastError.");
    if (dev == nullptr || errorDetail == nullptr) {
        EDM_LOGE(MODULE_NETWORK_DDK, "param is null");
        return OH_NETWORK_DDK_DEVICE_NOT_FOUND;
    }

    OHOS::HDI::Usb::NetworkDdk::V1_0::NetworkErrorDetail hdiError;
    int32_t connectionResult = CheckConnection(dev->connection);
    if (connectionResult != OH_NETWORK_DDK_SUCCESS) {
        return connectionResult;
    }
    int32_t ret = TransToDdkErrCode(g_ddk->GetLastError(dev->impl, hdiError));
    if (ret != OH_NETWORK_DDK_SUCCESS) {
        return ret;
    }

    errorDetail->errorCode = hdiError.errorCode;
    errorDetail->nativeError = hdiError.nativeError;
    errorDetail->protocol = static_cast<Network_Protocol>(hdiError.protocol);
    if (strncpy_s(errorDetail->description,
                  sizeof(errorDetail->description),
                  hdiError.description.c_str(),
                  sizeof(errorDetail->description) - 1) != EOK) {
        errorDetail->description[0] = '\0';
    }

    return OH_NETWORK_DDK_SUCCESS;
}

int32_t OH_Network_SendVendorRequest(Network_Device* dev,
                                     uint8_t requestType,
                                     uint8_t request,
                                     uint16_t value,
                                     uint16_t index,
                                     uint8_t* data,
                                     uint32_t dataLen,
                                     uint32_t* bytesTransferred)
{
    EDM_LOGI(MODULE_NETWORK_DDK, "OH_Network_SendVendorRequest.");
    if (dev == nullptr) {
        EDM_LOGE(MODULE_NETWORK_DDK, "param is null");
        return OH_NETWORK_DDK_DEVICE_NOT_FOUND;
    }

    if (dataLen > MAX_CONTROL_TRANSFER_LEN || (dataLen > 0 && data == nullptr)) {
        return OH_NETWORK_DDK_INVALID_PARAMETER;
    }

    bool isIn = (requestType & USB_DIR_IN) != 0;

    // OUT 请求使用应用提供的输入载荷。
    std::vector<uint8_t> hdiData;
    if (!isIn && data != nullptr && dataLen > 0) {
        hdiData.assign(data, data + dataLen);
    }

    // 输出数组承接 IN 方向的设备响应。
    std::vector<uint8_t> rxData;

    int32_t transferred = 0;
    int32_t connectionResult = CheckConnection(dev->connection);
    if (connectionResult != OH_NETWORK_DDK_SUCCESS) {
        return connectionResult;
    }
    int32_t ret = TransToDdkErrCode(
        g_ddk->SendVendorRequest(dev->impl, requestType, request, value, index, hdiData, dataLen, rxData, transferred));

    if (ret == OH_NETWORK_DDK_SUCCESS) {
        if (transferred < 0 || static_cast<uint32_t>(transferred) > dataLen ||
            (isIn && rxData.size() != static_cast<size_t>(transferred))) {
            return OH_NETWORK_DDK_SERVICE_ERROR;
        }
        if (isIn && transferred > 0) {
            std::memcpy(data, rxData.data(), static_cast<size_t>(transferred));
        }
    }

    if (bytesTransferred != nullptr) {
        *bytesTransferred = static_cast<uint32_t>(transferred);
    }
    return ret;
}

#else

// 服务未启用时保留公开符号，所有接口直接返回操作无效。

int32_t OH_Network_Init(void)
{
    return OH_NETWORK_DDK_INVALID_OPERATION;
}

int32_t OH_Network_Release(void)
{
    return OH_NETWORK_DDK_INVALID_OPERATION;
}

int32_t OH_Network_Open(uint64_t, Network_Device**)
{
    return OH_NETWORK_DDK_INVALID_OPERATION;
}

int32_t OH_Network_Close(Network_Device**)
{
    return OH_NETWORK_DDK_INVALID_OPERATION;
}

int32_t OH_Network_Start(Network_Device*)
{
    return OH_NETWORK_DDK_INVALID_OPERATION;
}

int32_t OH_Network_Stop(Network_Device*)
{
    return OH_NETWORK_DDK_INVALID_OPERATION;
}

int32_t OH_Network_GetProtocol(Network_Device*, Network_Protocol*)
{
    return OH_NETWORK_DDK_INVALID_OPERATION;
}

int32_t OH_Network_GetDeviceInfo(Network_Device*, NetworkDeviceInfo*)
{
    return OH_NETWORK_DDK_INVALID_OPERATION;
}

int32_t OH_Network_GetCapabilities(Network_Device*, uint32_t*)
{
    return OH_NETWORK_DDK_INVALID_OPERATION;
}

int32_t OH_Network_GetMacAddr(Network_Device*, uint8_t[6])
{
    return OH_NETWORK_DDK_INVALID_OPERATION;
}

int32_t OH_Network_SetMacAddr(Network_Device*, const uint8_t[6])
{
    return OH_NETWORK_DDK_INVALID_OPERATION;
}

int32_t OH_Network_GetMtu(Network_Device*, uint32_t*)
{
    return OH_NETWORK_DDK_INVALID_OPERATION;
}

int32_t OH_Network_GetLinkState(Network_Device*, Network_LinkStateInfo*)
{
    return OH_NETWORK_DDK_INVALID_OPERATION;
}

int32_t OH_Network_RegisterLinkCallback(Network_Device*, NetworkLinkCallback, NetworkErrorCallback, void*)
{
    return OH_NETWORK_DDK_INVALID_OPERATION;
}

int32_t OH_Network_SetPacketFilter(Network_Device*, uint16_t)
{
    return OH_NETWORK_DDK_INVALID_OPERATION;
}

int32_t OH_Network_SetMulticastFilter(Network_Device*, const uint8_t (*)[6], uint32_t)
{
    return OH_NETWORK_DDK_INVALID_OPERATION;
}

int32_t OH_Network_SetTxTerminationMode(Network_Device*, Network_TxTerminationMode)
{
    return OH_NETWORK_DDK_INVALID_OPERATION;
}

int32_t OH_Network_Send(Network_Device*, const uint8_t*, uint32_t, uint32_t*)
{
    return OH_NETWORK_DDK_INVALID_OPERATION;
}

int32_t OH_Network_RegisterRxCallback(Network_Device*, NetworkRxCallback, NetworkErrorCallback, void*)
{
    return OH_NETWORK_DDK_INVALID_OPERATION;
}

int32_t OH_Network_GetStats(Network_Device*, NetworkStats*)
{
    return OH_NETWORK_DDK_INVALID_OPERATION;
}

int32_t OH_Network_GetLastError(Network_Device*, NetworkErrorDetail*)
{
    return OH_NETWORK_DDK_INVALID_OPERATION;
}

int32_t
OH_Network_SendVendorRequest(Network_Device*, uint8_t, uint8_t, uint16_t, uint16_t, uint8_t*, uint32_t, uint32_t*)
{
    return OH_NETWORK_DDK_INVALID_OPERATION;
}

#endif // ENABLE_EXTERNAL_DEVICE_DDK_SERVICE
