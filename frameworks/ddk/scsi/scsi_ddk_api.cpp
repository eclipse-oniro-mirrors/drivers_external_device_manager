/*
 * Copyright (c) 2025-2026 Huawei Device Co., Ltd.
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

#include "scsi_peripheral_api.h"
#include "scsi_peripheral_types.h"

#ifdef ENABLE_EXTERNAL_DEVICE_DDK_SERVICE

#include <atomic>
#include <cerrno>
#include <iservmgr_hdi.h>
#include <limits>
#include <memory>
#include <memory.h>
#include <mutex>
#include <new>
#include <scsi/sg.h>
#include <securec.h>
#include <string>
#include <sys/mman.h>
#include <unistd.h>
#include <utility>
#include <vector>

#include "edm_errors.h"
#include "hilog_wrapper.h"
#include "v1_0/scsi_peripheral_ddk_proxy.h"

using namespace OHOS;
using namespace OHOS::ExternalDeviceManager;
namespace {
using OHOS::HDI::ServiceManager::V1_0::IServiceManager;
using OHOS::HDI::Usb::ScsiDdk::V1_0::IScsiPeripheralDdk;
using OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralDdkProxy;

struct DeathRecipientRegistration {
    // 登记监听时的原远端对象，注销时仍使用同一对象。
    sptr<IRemoteObject> remote;
    // 当前连接持有的死亡监听。
    sptr<IRemoteObject::DeathRecipient> recipient;
};

struct ScsiConnection {
    // 记录原连接的服务死亡状态，供设备句柄选择后续发送或本地清理路径。
    std::atomic<bool> remoteDied{false};
    DeathRecipientRegistration registration;
};

// 保护连接发布、摘除及监听关联；业务 IPC 在锁外发送。
std::mutex g_mutex;
// 应用负责协调 Init、Release 与在途调用的顺序。
sptr<IScsiPeripheralDdk> g_ddk;
// 当前模块连接；设备句柄保存创建时的连接实例。
std::shared_ptr<ScsiConnection> g_connection;

constexpr char SCSI_DDK_SERVICE_NAME[] = "scsi_peripheral_ddk_service";
constexpr uint32_t CAPACITY10_FIELDS_SIZE = 8;
constexpr uint32_t CAPACITY16_FIELDS_SIZE = 12;
constexpr uint8_t ONE_BYTE = 1;
constexpr uint8_t TWO_BYTE = 2;
constexpr uint8_t THREE_BYTE = 3;
constexpr uint8_t FOUR_BYTE = 4;
constexpr uint8_t FIVE_BYTE = 5;
constexpr uint8_t SIX_BYTE = 6;
constexpr uint8_t SEVEN_BYTE = 7;
constexpr uint8_t EIGHT_BYTE = 8;
constexpr uint8_t FIFTEEN_BYTE = 15;
constexpr uint8_t EIGHT_BIT = 8;
constexpr uint8_t SIXTEEN_BIT = 16;
constexpr uint8_t TWENTY_FOUR_BIT = 24;
constexpr uint8_t THIRTY_TWO_BIT = 32;
constexpr uint8_t FORTY_BIT = 40;
constexpr uint8_t FORTY_EIGHT_BIT = 48;
constexpr uint8_t FIFTY_SIX_BIT = 56;
constexpr uint8_t DESCRIPTOR_TYPE_INFORMATION = 0x00;
constexpr uint8_t DESCRIPTOR_TYPE_COMMAND_SPECIFIC_INFORMATION = 0x01;
constexpr uint8_t DESCRIPTOR_TYPE_SENSE_KEY_SPECIFIC = 0x02;
constexpr uint8_t ADDITIONAL_LENGTH_TEN = 0x0A;
constexpr uint8_t ADDITIONAL_LENGTH_SIX = 0x06;
constexpr uint8_t VALID_BIT = 0x80;
constexpr uint8_t MAST_RESPONSE_CODE = 0x7F;
constexpr uint8_t RESPONSE_CODE_70H = 0x70;
constexpr uint8_t RESPONSE_CODE_71H = 0x71;
constexpr uint8_t RESPONSE_CODE_72H = 0x72;
constexpr uint8_t RESPONSE_CODE_73H = 0x73;
constexpr uint32_t MASK_SENSE_KEY_SPECIFIC = 0x007FFFFF;
} // 匿名命名空间结束

struct ScsiPeripheral_Device {
    // 后续业务和 Close 使用原设备与接口标识定位服务端资源。
    uint64_t deviceId = 0;
    uint8_t interfaceIndex = 0;
    // 客户端持有的共享后备 fd，由 Close 关闭，应用映射由 Destroy 单独解除。
    int memMapFd = -1;
    // 设备句柄所属的服务连接，用于校验后续调用的连接归属。
    std::shared_ptr<ScsiConnection> connection;
};

// 分配设备句柄并记录当前模块连接。
ScsiPeripheral_Device *NewScsiPeripheralDevice()
{
    auto *device = new (std::nothrow) ScsiPeripheral_Device;
    if (device != nullptr) {
        device->connection = g_connection;
    }
    return device;
}

// 描述符按关闭路径处理后，销毁包装并清空调用方的句柄。
void DeleteScsiPeripheralDevice(ScsiPeripheral_Device **dev)
{
    delete *dev;
    *dev = nullptr;
}

static void RemoveDeathRecipient(const DeathRecipientRegistration &registration)
{
    if (registration.remote != nullptr && registration.recipient != nullptr) {
        registration.remote->RemoveDeathRecipient(registration.recipient);
    }
}

void SetDdk(sptr<IScsiPeripheralDdk> &ddk)
{
    auto connection = ddk == nullptr ? nullptr : std::make_shared<ScsiConnection>();
    DeathRecipientRegistration detached;
    sptr<IScsiPeripheralDdk> oldDdk;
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

static bool IsIpcFailure(int32_t result)
{
    if (result == HDF_SUCCESS || result == SCSIPERIPHERAL_DDK_NO_PERM ||
        result == SCSIPERIPHERAL_DDK_INVALID_PARAMETER) {
        return false;
    }
    // 服务端使用 SCSI 错误码；生成的代理在请求编码或回包解码失败时，
    // 均可能返回 HDF_ERR_INVALID_PARAM，需统一识别为通信失败。
    return result < SCSIPERIPHERAL_DDK_MEMORY_ERROR || result > SCSIPERIPHERAL_DDK_DEVICE_NOT_FOUND ||
        result == SCSIPERIPHERAL_DDK_SERVICE_ERROR;
}

static int32_t TransToDdkErrCode(int32_t result, const char *operation)
{
    if (result == HDF_SUCCESS) {
        return SCSIPERIPHERAL_DDK_SUCCESS;
    }
    if (IsIpcFailure(result)) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "%{public}s: HDI request/reply failed, result=%{public}d",
            operation, result);
        return SCSIPERIPHERAL_DDK_SERVICE_ERROR;
    }
    return result;
}

// 发送前检查原连接仍可用，并确认它与当前模块代理关联的连接一致。
static int32_t CheckConnection(const std::shared_ptr<ScsiConnection> &connection)
{
    if (connection != nullptr && connection->remoteDied.load()) {
        return SCSIPERIPHERAL_DDK_SERVICE_ERROR;
    }
    if (connection == nullptr || g_ddk == nullptr) {
        return SCSIPERIPHERAL_DDK_INIT_ERROR;
    }
    return g_connection == connection ? SCSIPERIPHERAL_DDK_SUCCESS : SCSIPERIPHERAL_DDK_SERVICE_ERROR;
}

static inline uint32_t GetUint24(unsigned char *buf, int start)
{
    return (
        (static_cast<uint32_t>(buf[start]) << SIXTEEN_BIT) |
        (static_cast<uint32_t>(buf[start + ONE_BYTE]) << EIGHT_BIT) |
        (static_cast<uint32_t>(buf[start + TWO_BYTE]))
    );
}

static inline uint32_t GetUint32(unsigned char *buf, int start)
{
    return (
        (static_cast<uint32_t>(buf[start]) << TWENTY_FOUR_BIT) |
        (static_cast<uint32_t>(buf[start + ONE_BYTE]) << SIXTEEN_BIT) |
        (static_cast<uint32_t>(buf[start + TWO_BYTE]) << EIGHT_BIT) |
        (static_cast<uint32_t>(buf[start + THREE_BYTE]))
    );
}

static inline uint64_t GetUint64(unsigned char *buf, int start)
{
    return (
        (static_cast<uint64_t>(buf[start]) << FIFTY_SIX_BIT) |
        (static_cast<uint64_t>(buf[start + ONE_BYTE]) << FORTY_EIGHT_BIT) |
        (static_cast<uint64_t>(buf[start + TWO_BYTE]) << FORTY_BIT) |
        (static_cast<uint64_t>(buf[start + THREE_BYTE]) << THIRTY_TWO_BIT) |
        (static_cast<uint64_t>(buf[start + FOUR_BYTE]) << TWENTY_FOUR_BIT) |
        (static_cast<uint64_t>(buf[start + FIVE_BYTE]) << SIXTEEN_BIT) |
        (static_cast<uint64_t>(buf[start + SIX_BYTE]) << EIGHT_BIT) |
        (static_cast<uint64_t>(buf[start + SEVEN_BYTE]))
    );
}

static bool CopyDataToArray(const std::vector<uint8_t> &data, char *arr, uint32_t arrLen)
{
    if (arr == nullptr || data.size() > arrLen) {
        return false;
    }

    size_t i = 0;
    while (i < data.size()) {
        arr[i] = data[i];
        ++i;
    }
    arr[arrLen - 1] = '\0';

    return true;
}

// 先验证有效 Sense 长度并在临时结构中完成复制，通过后再交付完整响应。
static int32_t CopyResponse(const OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralResponse &srcResp,
    ScsiPeripheral_Response *desResp)
{
    ScsiPeripheral_Response response{};
    const size_t senseLength = srcResp.sbLenWr;
    if (senseLength > srcResp.senseData.size() || senseLength > sizeof(response.senseData) ||
        (senseLength != 0 &&
        memcpy_s(response.senseData, sizeof(response.senseData), srcResp.senseData.data(), senseLength) != EOK)) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "Invalid Sense length in HDI reply");
        return SCSIPERIPHERAL_DDK_MEMORY_ERROR;
    }

    response.status = static_cast<ScsiPeripheral_Status>(srcResp.status);
    response.maskedStatus = srcResp.maskedStatus;
    response.msgStatus = srcResp.msgStatus;
    response.sbLenWr = srcResp.sbLenWr;
    response.hostStatus = srcResp.hostStatus;
    response.driverStatus = srcResp.driverStatus;
    response.resId = srcResp.resId;
    response.duration = srcResp.duration;

    *desResp = response;
    return SCSIPERIPHERAL_DDK_SUCCESS;
}

// 复制命令响应，并在复制成功后回填映射的实际传输长度。
static int32_t CopyMappedResponse(const OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralResponse &hdiResponse,
    ScsiPeripheral_DeviceMemMap &mapping, ScsiPeripheral_Response *response)
{
    int32_t result = CopyResponse(hdiResponse, response);
    if (result == SCSIPERIPHERAL_DDK_SUCCESS) {
        mapping.transferredLength = hdiResponse.transferredLength;
    }
    return result;
}

// 映射尺寸同时受 HDI 字段宽度和文件偏移类型的表示范围约束。
static bool IsMappingSizeValid(size_t size)
{
    return size > 0 && size <= std::numeric_limits<uint32_t>::max() &&
        size <= static_cast<uint64_t>(std::numeric_limits<off_t>::max());
}

static void ToHdi(const ScsiPeripheral_IORequest *request,
    OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralIORequest &hdiRequest)
{
    hdiRequest.lbAddress = request->lbAddress;
    hdiRequest.transferLength = request->transferLength;
    hdiRequest.control = request->control;
    hdiRequest.byte1 = request->byte1;
    hdiRequest.byte6 = request->byte6;
    hdiRequest.memMapSize = static_cast<uint32_t>(request->data->size);
    hdiRequest.offset = request->data->offset;
    hdiRequest.bufferLength = request->data->bufferLength;
    hdiRequest.timeout = request->timeout;
}

// 解析有效 Sense 范围内的描述符，逐项校验描述符头和内容长度。
static int32_t ParseDescriptorFormatSense(uint8_t *senseData, uint8_t senseDataLen,
    ScsiPeripheral_BasicSenseInfo *senseInfo)
{
    if (senseDataLen < SCSIPERIPHERAL_MIN_DESCRIPTOR_FORMAT_SENSE) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "sense data len is invalid");
        return SCSIPERIPHERAL_DDK_INVALID_PARAMETER;
    }

    uint8_t additionalSenseLen = senseData[EIGHT_BYTE - 1];
    if (senseDataLen > additionalSenseLen + EIGHT_BYTE) {
        senseDataLen = additionalSenseLen + EIGHT_BYTE;
    }

    size_t idx;
    uint8_t descLen;

    for (idx = EIGHT_BYTE; idx + TWO_BYTE <= senseDataLen; idx += descLen + TWO_BYTE) {
        uint8_t descType = senseData[idx];
        descLen = senseData[idx + 1];

        if (idx + descLen + TWO_BYTE > senseDataLen) {
            break;
        }

        switch (descType) {
            case DESCRIPTOR_TYPE_INFORMATION:
                if (descLen == ADDITIONAL_LENGTH_TEN) {
                    senseInfo->valid = senseData[idx + TWO_BYTE] & VALID_BIT;
                    senseInfo->information = GetUint64(senseData, idx + FOUR_BYTE);
                }
                break;
            case DESCRIPTOR_TYPE_COMMAND_SPECIFIC_INFORMATION:
                if (descLen == ADDITIONAL_LENGTH_TEN) {
                    senseInfo->commandSpecific = GetUint64(senseData, idx + FOUR_BYTE);
                }
                break;
            case DESCRIPTOR_TYPE_SENSE_KEY_SPECIFIC:
                if (descLen == ADDITIONAL_LENGTH_SIX) {
                    senseInfo->sksv = senseData[idx + FOUR_BYTE] & VALID_BIT;
                    senseInfo->senseKeySpecific = GetUint24(senseData, idx + FOUR_BYTE) & MASK_SENSE_KEY_SPECIFIC;
                }
                break;
            default:
                break;
        }
    }

    return SCSIPERIPHERAL_DDK_SUCCESS;
}

static int32_t ParseFixedFormatSense(uint8_t *senseData, uint8_t senseDataLen, ScsiPeripheral_BasicSenseInfo *senseInfo)
{
    if (senseDataLen < SCSIPERIPHERAL_MIN_FIXED_FORMAT_SENSE) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "sense data len is invalid");
        return SCSIPERIPHERAL_DDK_INVALID_PARAMETER;
    }

    senseInfo->valid = senseData[0] & VALID_BIT;

    if (senseInfo->valid) {
        senseInfo->information = GetUint32(senseData, THREE_BYTE);
    }
    senseInfo->commandSpecific = GetUint32(senseData, EIGHT_BYTE);
    senseInfo->sksv = senseData[FIFTEEN_BYTE] & VALID_BIT;
    senseInfo->senseKeySpecific = GetUint24(senseData, FIFTEEN_BYTE) & MASK_SENSE_KEY_SPECIFIC;

    return SCSIPERIPHERAL_DDK_SUCCESS;
}

class ScsiPeripheralDeathRecipient : public IRemoteObject::DeathRecipient {
public:
    explicit ScsiPeripheralDeathRecipient(const std::shared_ptr<ScsiConnection> &connection)
        : connection_(connection)
    {
    }

    void OnRemoteDied(const wptr<IRemoteObject> &object) override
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
            // 标记当前连接的服务死亡状态，并摘除对应的死亡监听登记。
            if (g_connection == connection) {
                detached = std::exchange(registration, {});
            }
        }
        RemoveDeathRecipient(detached);
    }

private:
    std::weak_ptr<ScsiConnection> connection_;
};

int32_t OH_ScsiPeripheral_Init(void)
{
    if (CheckConnection(g_connection) == SCSIPERIPHERAL_DDK_SUCCESS) {
        return TransToDdkErrCode(g_ddk->Init(), __func__);
    }

    auto serviceManager = IServiceManager::Get();
    if (serviceManager == nullptr) {
        return SCSIPERIPHERAL_DDK_SERVICE_ERROR;
    }
    auto remote = serviceManager->GetService(SCSI_DDK_SERVICE_NAME);
    if (remote == nullptr) {
        return SCSIPERIPHERAL_DDK_SERVICE_ERROR;
    }
    // 代理始终绑定原远端对象，设备句柄在整个生命周期内关联该连接。
    sptr<IScsiPeripheralDdk> proxy = new (std::nothrow) ScsiPeripheralDdkProxy(remote);
    if (proxy == nullptr) {
        return SCSIPERIPHERAL_DDK_MEMORY_ERROR;
    }
    int32_t result = TransToDdkErrCode(proxy->Init(), __func__);
    if (result != SCSIPERIPHERAL_DDK_SUCCESS) {
        return result;
    }
    auto connection = std::make_shared<ScsiConnection>();
    auto &registration = connection->registration;
    registration.remote = std::move(remote);
    registration.recipient = new (std::nothrow) ScsiPeripheralDeathRecipient(connection);
    if (registration.recipient == nullptr) {
        return SCSIPERIPHERAL_DDK_MEMORY_ERROR;
    }
    if (!registration.remote->AddDeathRecipient(registration.recipient)) {
        return SCSIPERIPHERAL_DDK_SERVICE_ERROR;
    }

    DeathRecipientRegistration detached;
    sptr<IScsiPeripheralDdk> oldDdk;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        if (connection->remoteDied.load()) {
            detached = std::exchange(registration, {});
            result = SCSIPERIPHERAL_DDK_SERVICE_ERROR;
        } else {
            oldDdk = std::exchange(g_ddk, std::move(proxy));
            g_connection = std::move(connection);
        }
    }
    RemoveDeathRecipient(detached);
    return result;
}

int32_t OH_ScsiPeripheral_Release(void)
{
    auto connection = g_connection;
    int32_t result = CheckConnection(connection);
    if (connection == nullptr) {
        return result;
    }
    if (result == SCSIPERIPHERAL_DDK_SUCCESS) {
        result = TransToDdkErrCode(g_ddk->Release(), __func__);
    }
    DeathRecipientRegistration detached;
    sptr<IScsiPeripheralDdk> oldDdk;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        detached = std::exchange(connection->registration, {});
        oldDdk = std::exchange(g_ddk, {});
        g_connection.reset();
    }
    RemoveDeathRecipient(detached);
    return result;
}

// 收到有效后备 fd 后发布句柄；回包未确认时按原接口标识发起一次 Close。
int32_t OH_ScsiPeripheral_Open(uint64_t deviceId, uint8_t interfaceIndex, ScsiPeripheral_Device **dev)
{
    if (dev == nullptr) {
        return SCSIPERIPHERAL_DDK_INVALID_PARAMETER;
    }
    std::unique_ptr<ScsiPeripheral_Device> device(new (std::nothrow) ScsiPeripheral_Device);
    if (device == nullptr) {
        return SCSIPERIPHERAL_DDK_MEMORY_ERROR;
    }
    int memMapFd = -1;
    auto connection = g_connection;
    int32_t result = CheckConnection(connection);
    if (result != SCSIPERIPHERAL_DDK_SUCCESS) {
        return result;
    }

    result = g_ddk->Open(deviceId, interfaceIndex, memMapFd);
    if (result == HDF_SUCCESS && memMapFd < 0) {
        result = HDF_ERR_INVALID_PARAM;
    }
    if (result != HDF_SUCCESS) {
        if (memMapFd >= 0) {
            close(memMapFd);
        }
        if (IsIpcFailure(result) && CheckConnection(connection) == SCSIPERIPHERAL_DDK_SUCCESS) {
            int32_t closeResult = g_ddk->Close(deviceId, interfaceIndex);
            if (closeResult != HDF_SUCCESS && closeResult != SCSIPERIPHERAL_DDK_DEVICE_NOT_FOUND) {
                EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "Open cleanup failed, result=%{public}d", closeResult);
            }
        }
        return TransToDdkErrCode(result, __func__);
    }

    device->deviceId = deviceId;
    device->interfaceIndex = interfaceIndex;
    device->memMapFd = memMapFd;
    device->connection = std::move(connection);
    *dev = device.release();
    return SCSIPERIPHERAL_DDK_SUCCESS;
}

int32_t OH_ScsiPeripheral_Close(ScsiPeripheral_Device **dev)
{
    if (dev == nullptr || *dev == nullptr) {
        return SCSIPERIPHERAL_DDK_INVALID_PARAMETER;
    }
    auto &device = **dev;
    if (device.connection == nullptr) {
        return SCSIPERIPHERAL_DDK_INIT_ERROR;
    }
    if (!device.connection->remoteDied.load()) {
        int32_t result = SCSIPERIPHERAL_DDK_SERVICE_ERROR;
        if (CheckConnection(device.connection) == SCSIPERIPHERAL_DDK_SUCCESS) {
            result = g_ddk->Close(device.deviceId, device.interfaceIndex);
        }
        if (result != HDF_SUCCESS && result != SCSIPERIPHERAL_DDK_DEVICE_NOT_FOUND &&
            !device.connection->remoteDied.load()) {
            return TransToDdkErrCode(result, __func__);
        }
    }
    if (device.memMapFd >= 0) {
        int fd = device.memMapFd;
        device.memMapFd = -1;
        if (close(fd) < 0) {
            EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "Close local mapping fd failed, errno=%{public}d", errno);
        }
    }
    DeleteScsiPeripheralDevice(dev);
    return SCSIPERIPHERAL_DDK_SUCCESS;
}

int32_t OH_ScsiPeripheral_TestUnitReady(ScsiPeripheral_Device *dev, ScsiPeripheral_TestUnitReadyRequest *request,
    ScsiPeripheral_Response *response)
{
    if (dev == nullptr || request == nullptr || response == nullptr) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "param is null");
        return SCSIPERIPHERAL_DDK_INVALID_PARAMETER;
    }

    OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralTestUnitReadyRequest hdiRequest{};
    hdiRequest.control = request->control;
    hdiRequest.timeout = request->timeout;
    OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralResponse hdiResponse;
    hdiResponse.senseData.resize(sizeof(response->senseData));

    int32_t ret = CheckConnection(dev->connection);
    if (ret != SCSIPERIPHERAL_DDK_SUCCESS) {
        return ret;
    }
    ret = TransToDdkErrCode(g_ddk->TestUnitReady(dev->deviceId, dev->interfaceIndex, hdiRequest, hdiResponse), __func__);
    if (ret != SCSIPERIPHERAL_DDK_SUCCESS) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "test unit ready failed");
        return ret;
    }

    return CopyResponse(hdiResponse, response);
}

int32_t OH_ScsiPeripheral_Inquiry(ScsiPeripheral_Device *dev, ScsiPeripheral_InquiryRequest *request,
    ScsiPeripheral_InquiryInfo *inquiryInfo, ScsiPeripheral_Response *response)
{
    if (dev == nullptr || request == nullptr || inquiryInfo == nullptr || inquiryInfo->data == nullptr ||
        response == nullptr ||
        !IsMappingSizeValid(inquiryInfo->data->size)) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "param is null");
        return SCSIPERIPHERAL_DDK_INVALID_PARAMETER;
    }

    OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralInquiryRequest hdiInquiryRequest;
    hdiInquiryRequest.pageCode = request->pageCode;
    hdiInquiryRequest.allocationLength = request->allocationLength;
    hdiInquiryRequest.control = request->control;
    hdiInquiryRequest.byte1 = request->byte1;
    hdiInquiryRequest.memMapSize = static_cast<uint32_t>(inquiryInfo->data->size);
    hdiInquiryRequest.offset = inquiryInfo->data->offset;
    hdiInquiryRequest.timeout = request->timeout;

    OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralInquiryInfo hdiInquiryInfo;
    hdiInquiryInfo.idVendor.resize(SCSIPERIPHERAL_VENDOR_ID_LEN);
    hdiInquiryInfo.idProduct.resize(sizeof(inquiryInfo->idProduct));
    hdiInquiryInfo.revProduct.resize(sizeof(inquiryInfo->revProduct));
    OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralResponse hdiResponse;
    hdiResponse.senseData.resize(sizeof(response->senseData));

    int32_t ret = CheckConnection(dev->connection);
    if (ret != SCSIPERIPHERAL_DDK_SUCCESS) {
        return ret;
    }
    ret = TransToDdkErrCode(g_ddk->Inquiry(dev->deviceId, dev->interfaceIndex, hdiInquiryRequest, hdiInquiryInfo, hdiResponse), __func__);
    if (ret != SCSIPERIPHERAL_DDK_SUCCESS) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "inquiry failed");
        return ret;
    }

    ScsiPeripheral_InquiryInfo output{};
    output.data = inquiryInfo->data;
    output.deviceType = hdiInquiryInfo.deviceType;
    if (!CopyDataToArray(hdiInquiryInfo.idVendor, output.idVendor, sizeof(output.idVendor))) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "copy idVendor failed");
        return SCSIPERIPHERAL_DDK_MEMORY_ERROR;
    }
    if (!CopyDataToArray(hdiInquiryInfo.idProduct, output.idProduct, sizeof(output.idProduct))) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "copy idProduct failed");
        return SCSIPERIPHERAL_DDK_MEMORY_ERROR;
    }
    if (!CopyDataToArray(hdiInquiryInfo.revProduct, output.revProduct, sizeof(output.revProduct))) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "copy revProduct failed");
        return SCSIPERIPHERAL_DDK_MEMORY_ERROR;
    }
    ret = CopyMappedResponse(hdiResponse, *output.data, response);
    if (ret == SCSIPERIPHERAL_DDK_SUCCESS) {
        *inquiryInfo = output;
    }
    return ret;
}

int32_t OH_ScsiPeripheral_ReadCapacity10(ScsiPeripheral_Device *dev, ScsiPeripheral_ReadCapacityRequest *request,
    ScsiPeripheral_CapacityInfo *capacityInfo, ScsiPeripheral_Response *response)
{
    if (dev == nullptr || request == nullptr || capacityInfo == nullptr || response == nullptr) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "param is null");
        return SCSIPERIPHERAL_DDK_INVALID_PARAMETER;
    }

    OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralReadCapacityRequest hdiRequest{};
    hdiRequest.lbAddress = request->lbAddress;
    hdiRequest.control = request->control;
    hdiRequest.byte8 = request->byte8;
    hdiRequest.timeout = request->timeout;
    OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralCapacityInfo hdiCapacityInfo;
    OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralResponse hdiResponse;
    hdiResponse.senseData.resize(sizeof(response->senseData));

    int32_t ret = CheckConnection(dev->connection);
    if (ret != SCSIPERIPHERAL_DDK_SUCCESS) {
        return ret;
    }
    ret = TransToDdkErrCode(g_ddk->ReadCapacity10(dev->deviceId, dev->interfaceIndex, hdiRequest, hdiCapacityInfo,
        hdiResponse), __func__);
    if (ret != SCSIPERIPHERAL_DDK_SUCCESS) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "readcapacity10 failed");
        return ret;
    }

    ret = CopyResponse(hdiResponse, response);
    if (ret == SCSIPERIPHERAL_DDK_SUCCESS && hdiResponse.transferredLength >= CAPACITY10_FIELDS_SIZE) {
        capacityInfo->lbAddress = hdiCapacityInfo.lbAddress;
        capacityInfo->lbLength = hdiCapacityInfo.lbLength;
    }
    return ret;
}

int32_t OH_ScsiPeripheral_RequestSense(ScsiPeripheral_Device *dev, ScsiPeripheral_RequestSenseRequest *request,
    ScsiPeripheral_Response *response)
{
    if (dev == nullptr || request == nullptr || response == nullptr) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "param is null");
        return SCSIPERIPHERAL_DDK_INVALID_PARAMETER;
    }

    OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralRequestSenseRequest hdiRequest{};
    hdiRequest.allocationLength = request->allocationLength;
    hdiRequest.control = request->control;
    hdiRequest.byte1 = request->byte1;
    hdiRequest.timeout = request->timeout;
    OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralResponse hdiResponse;
    hdiResponse.senseData.resize(sizeof(response->senseData));

    int32_t ret = CheckConnection(dev->connection);
    if (ret != SCSIPERIPHERAL_DDK_SUCCESS) {
        return ret;
    }
    ret = TransToDdkErrCode(g_ddk->RequestSense(dev->deviceId, dev->interfaceIndex, hdiRequest, hdiResponse), __func__);
    if (ret != SCSIPERIPHERAL_DDK_SUCCESS) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "request sense failed");
        return ret;
    }

    return CopyResponse(hdiResponse, response);
}

int32_t OH_ScsiPeripheral_Read10(ScsiPeripheral_Device *dev, ScsiPeripheral_IORequest *request,
    ScsiPeripheral_Response *response)
{
    EDM_LOGD(MODULE_SCSIPERIPHERAL_DDK, "Read10 start");
    if (dev == nullptr || request == nullptr || request->data == nullptr || response == nullptr ||
        !IsMappingSizeValid(request->data->size)) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "param is null");
        return SCSIPERIPHERAL_DDK_INVALID_PARAMETER;
    }

    OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralIORequest hdiIORequest;
    ToHdi(request, hdiIORequest);
    OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralResponse hdiResponse;
    hdiResponse.senseData.resize(sizeof(response->senseData));

    int32_t ret = CheckConnection(dev->connection);
    if (ret != SCSIPERIPHERAL_DDK_SUCCESS) {
        return ret;
    }
    ret = TransToDdkErrCode(g_ddk->Read10(dev->deviceId, dev->interfaceIndex, hdiIORequest, hdiResponse), __func__);
    if (ret !=  SCSIPERIPHERAL_DDK_SUCCESS) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "read10 failed");
        return ret;
    }

    return CopyMappedResponse(hdiResponse, *request->data, response);
}

int32_t OH_ScsiPeripheral_Write10(ScsiPeripheral_Device *dev, ScsiPeripheral_IORequest *request,
    ScsiPeripheral_Response *response)
{
    if (dev == nullptr || request == nullptr || request->data == nullptr || response == nullptr ||
        !IsMappingSizeValid(request->data->size)) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "param is null");
        return SCSIPERIPHERAL_DDK_INVALID_PARAMETER;
    }

    OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralIORequest hdiIORequest;
    ToHdi(request, hdiIORequest);
    OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralResponse hdiResponse;
    hdiResponse.senseData.resize(sizeof(response->senseData));

    int32_t ret = CheckConnection(dev->connection);
    if (ret != SCSIPERIPHERAL_DDK_SUCCESS) {
        return ret;
    }
    ret = TransToDdkErrCode(g_ddk->Write10(dev->deviceId, dev->interfaceIndex, hdiIORequest, hdiResponse), __func__);
    if (ret !=  SCSIPERIPHERAL_DDK_SUCCESS) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "write10 failed");
        return ret;
    }

    return CopyMappedResponse(hdiResponse, *request->data, response);
}

int32_t OH_ScsiPeripheral_Verify10(ScsiPeripheral_Device *dev, ScsiPeripheral_VerifyRequest *request,
    ScsiPeripheral_Response *response)
{
    if (dev == nullptr || request == nullptr || response == nullptr) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "param is null");
        return SCSIPERIPHERAL_DDK_INVALID_PARAMETER;
    }

    OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralVerifyRequest hdiVerifyRequest;
    hdiVerifyRequest.lbAddress = request->lbAddress;
    hdiVerifyRequest.verificationLength = request->verificationLength;
    hdiVerifyRequest.control = request->control;
    hdiVerifyRequest.byte1 = request->byte1;
    hdiVerifyRequest.byte6 = request->byte6;
    hdiVerifyRequest.timeout = request->timeout;
    OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralResponse hdiResponse;
    hdiResponse.senseData.resize(sizeof(response->senseData));

    int32_t ret = CheckConnection(dev->connection);
    if (ret != SCSIPERIPHERAL_DDK_SUCCESS) {
        return ret;
    }
    ret = TransToDdkErrCode(g_ddk->Verify10(dev->deviceId, dev->interfaceIndex, hdiVerifyRequest, hdiResponse), __func__);
    if (ret != SCSIPERIPHERAL_DDK_SUCCESS) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "verify10 failed");
        return ret;
    }

    return CopyResponse(hdiResponse, response);
}

int32_t OH_ScsiPeripheral_SendRequestByCdb(ScsiPeripheral_Device *dev, ScsiPeripheral_Request *request,
    ScsiPeripheral_Response *response)
{
    EDM_LOGD(MODULE_SCSIPERIPHERAL_DDK, "SendRequestByCDB start");
    if (dev == nullptr || request == nullptr || request->data == nullptr || response == nullptr) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "param is null");
        return SCSIPERIPHERAL_DDK_INVALID_PARAMETER;
    }
    if (request->cdbLength == 0 ||
        request->cdbLength > SCSIPERIPHERAL_MAX_CMD_DESC_BLOCK_LEN ||
        (request->dataTransferDirection != SG_DXFER_NONE && !IsMappingSizeValid(request->data->size))) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "Invalid CDB length or mapping size");
        return SCSIPERIPHERAL_DDK_INVALID_PARAMETER;
    }

    OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralRequest hdiRequest{};
    hdiRequest.dataTransferDirection = request->dataTransferDirection;
    if (request->dataTransferDirection != SG_DXFER_NONE) {
        hdiRequest.memMapSize = static_cast<uint32_t>(request->data->size);
        hdiRequest.offset = request->data->offset;
        hdiRequest.bufferLength = request->data->bufferLength;
    }
    hdiRequest.timeout = request->timeout;
    hdiRequest.commandDescriptorBlock.assign(request->commandDescriptorBlock,
        request->commandDescriptorBlock + request->cdbLength);
    OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralResponse hdiResponse;
    hdiResponse.senseData.resize(sizeof(response->senseData));

    int32_t ret = CheckConnection(dev->connection);
    if (ret != SCSIPERIPHERAL_DDK_SUCCESS) {
        return ret;
    }
    ret = TransToDdkErrCode(g_ddk->SendRequestByCDB(dev->deviceId, dev->interfaceIndex, hdiRequest, hdiResponse), __func__);
    if (ret !=  SCSIPERIPHERAL_DDK_SUCCESS) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "send request by cdb failed");
        return ret;
    }

    return CopyMappedResponse(hdiResponse, *request->data, response);
}

// 在客户端设置后备对象大小并建立共享映射；描述符封装失败时解除已建映射。
int32_t OH_ScsiPeripheral_CreateDeviceMemMap(ScsiPeripheral_Device *dev, size_t size,
    ScsiPeripheral_DeviceMemMap **devMmap)
{
    if (dev == nullptr || devMmap == nullptr || !IsMappingSizeValid(size)) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "param is null");
        return SCSIPERIPHERAL_DDK_INVALID_PARAMETER;
    }
    if (dev->memMapFd < 0) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "memMapFd is invalid");
        return SCSIPERIPHERAL_DDK_INVALID_PARAMETER;
    }

    if (ftruncate(dev->memMapFd, static_cast<off_t>(size)) < 0) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "ftruncate failed, errno=%{public}d", errno);
        return SCSIPERIPHERAL_DDK_IO_ERROR;
    }
    auto buffer = static_cast<uint8_t *>(mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED, dev->memMapFd, 0));
    if (buffer == MAP_FAILED) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "mmap failed, errno=%{public}d", errno);
        return SCSIPERIPHERAL_DDK_MEMORY_ERROR;
    }

    auto *memMap = new (std::nothrow) ScsiPeripheral_DeviceMemMap{buffer, size, 0,
        static_cast<uint32_t>(size), 0};
    if (memMap == nullptr) {
        munmap(buffer, size);
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "alloc dev mem failed, errno=%{public}d", errno);
        return SCSIPERIPHERAL_DDK_MEMORY_ERROR;
    }

    *devMmap = memMap;
    return SCSIPERIPHERAL_DDK_SUCCESS;
}

// 解除应用映射并销毁映射描述结构。
int32_t OH_ScsiPeripheral_DestroyDeviceMemMap(ScsiPeripheral_DeviceMemMap *devMmap)
{
    if (devMmap == nullptr) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "devMmap is nullptr");
        return SCSIPERIPHERAL_DDK_INVALID_PARAMETER;
    }

    if (munmap(devMmap->address, devMmap->size) != 0) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "munmap failed, errno=%{public}d", errno);
        return SCSIPERIPHERAL_DDK_MEMORY_ERROR;
    }
    delete devMmap;
    return SCSIPERIPHERAL_DDK_SUCCESS;
}

int32_t OH_ScsiPeripheral_ParseBasicSenseInfo(uint8_t *senseData, uint8_t senseDataLen,
    ScsiPeripheral_BasicSenseInfo *senseInfo)
{
    if (senseData == nullptr || senseDataLen == 0 || senseInfo == nullptr) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "param is null");
        return SCSIPERIPHERAL_DDK_INVALID_PARAMETER;
    }

    senseInfo->responseCode = senseData[0] & MAST_RESPONSE_CODE;

    if (senseInfo->responseCode == RESPONSE_CODE_70H || senseInfo->responseCode == RESPONSE_CODE_71H) {
        return ParseFixedFormatSense(senseData, senseDataLen, senseInfo);
    } else if (senseInfo->responseCode == RESPONSE_CODE_72H || senseInfo->responseCode == RESPONSE_CODE_73H) {
        return ParseDescriptorFormatSense(senseData, senseDataLen, senseInfo);
    }

    return SCSIPERIPHERAL_DDK_INVALID_PARAMETER;
}

static void ToHdiIO16(const ScsiPeripheral_IO16Request *request, OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralIO16Request &hdiRequest)
{
    hdiRequest.lbAddress = request->lbAddress;
    hdiRequest.transferLength = request->transferLength;
    hdiRequest.control = request->control;
    hdiRequest.byte1 = request->byte1;
    hdiRequest.byte14 = request->byte14;
    hdiRequest.memMapSize = static_cast<uint32_t>(request->data->size);
    hdiRequest.offset = request->data->offset;
    hdiRequest.bufferLength = request->data->bufferLength;
    hdiRequest.timeout = request->timeout;
}

int32_t OH_ScsiPeripheral_ReadCapacity16(ScsiPeripheral_Device *dev, const ScsiPeripheral_ReadCapacity16Request *request,
    ScsiPeripheral_Capacity16Info *capacityInfo, ScsiPeripheral_Response *response)
{
    EDM_LOGI(MODULE_SCSIPERIPHERAL_DDK, "ReadCapacity16 start");
    if (dev == nullptr || request == nullptr || capacityInfo == nullptr || response == nullptr) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "param is null");
        return SCSIPERIPHERAL_DDK_INVALID_PARAMETER;
    }

    OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralReadCapacity16Request hdiRequest;
    hdiRequest.control = request->control;
    hdiRequest.timeout = request->timeout;

    OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralCapacity16Info hdiCapacityInfo;
    OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralResponse hdiResponse;
    hdiResponse.senseData.resize(sizeof(response->senseData));

    int32_t ret = CheckConnection(dev->connection);
    if (ret != SCSIPERIPHERAL_DDK_SUCCESS) {
        return ret;
    }
    ret = TransToDdkErrCode(g_ddk->ReadCapacity16(dev->deviceId, dev->interfaceIndex, hdiRequest, hdiCapacityInfo, hdiResponse), __func__);
    if (ret != SCSIPERIPHERAL_DDK_SUCCESS) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "readcapacity16 failed");
        return ret;
    }

    ret = CopyResponse(hdiResponse, response);
    if (ret == SCSIPERIPHERAL_DDK_SUCCESS && hdiResponse.transferredLength >= CAPACITY16_FIELDS_SIZE) {
        capacityInfo->returnedLba = hdiCapacityInfo.returnedLba;
        capacityInfo->lbLength = hdiCapacityInfo.lbLength;
    }
    return ret;
}

int32_t OH_ScsiPeripheral_Read16(ScsiPeripheral_Device *dev, const ScsiPeripheral_IO16Request *request,
    ScsiPeripheral_Response *response)
{
    EDM_LOGD(MODULE_SCSIPERIPHERAL_DDK, "Read16 start");
    if (dev == nullptr || request == nullptr || request->data == nullptr || response == nullptr ||
        !IsMappingSizeValid(request->data->size)) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "param is null");
        return SCSIPERIPHERAL_DDK_INVALID_PARAMETER;
    }
    OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralIO16Request hdiIORequest;
    ToHdiIO16(request, hdiIORequest);
    OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralResponse hdiResponse;
    hdiResponse.senseData.resize(sizeof(response->senseData));

    int32_t ret = CheckConnection(dev->connection);
    if (ret != SCSIPERIPHERAL_DDK_SUCCESS) {
        return ret;
    }
    ret = TransToDdkErrCode(g_ddk->Read16(dev->deviceId, dev->interfaceIndex, hdiIORequest, hdiResponse), __func__);
    if (ret !=  SCSIPERIPHERAL_DDK_SUCCESS) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "read10 failed");
        return ret;
    }
    return CopyMappedResponse(hdiResponse, *request->data, response);
}

int32_t OH_ScsiPeripheral_Write16(ScsiPeripheral_Device *dev, const ScsiPeripheral_IO16Request *request,
    ScsiPeripheral_Response *response)
{
    if (dev == nullptr || request == nullptr || request->data == nullptr || response == nullptr ||
        !IsMappingSizeValid(request->data->size)) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "param is null");
        return SCSIPERIPHERAL_DDK_INVALID_PARAMETER;
    }
    OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralIO16Request hdiIORequest;
    ToHdiIO16(request, hdiIORequest);
    OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralResponse hdiResponse;
    hdiResponse.senseData.resize(sizeof(response->senseData));

    int32_t ret = CheckConnection(dev->connection);
    if (ret != SCSIPERIPHERAL_DDK_SUCCESS) {
        return ret;
    }
    ret = TransToDdkErrCode(g_ddk->Write16(dev->deviceId, dev->interfaceIndex, hdiIORequest, hdiResponse), __func__);
    if (ret !=  SCSIPERIPHERAL_DDK_SUCCESS) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "write10 failed");
        return ret;
    }
    return CopyMappedResponse(hdiResponse, *request->data, response);
}

int32_t OH_ScsiPeripheral_Verify16(ScsiPeripheral_Device *dev, const ScsiPeripheral_Verify16Request *request, ScsiPeripheral_Response *response)
{
    EDM_LOGI(MODULE_SCSIPERIPHERAL_DDK, "Verify16 start");
    if (dev == nullptr || request == nullptr || response == nullptr) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "param is null");
        return SCSIPERIPHERAL_DDK_INVALID_PARAMETER;
    }

    OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralVerify16Request hdiVerifyRequest;
    hdiVerifyRequest.lbAddress = request->lbAddress;
    hdiVerifyRequest.verificationLength = request->verificationLength;
    hdiVerifyRequest.control = request->control;
    hdiVerifyRequest.byte1 = request->byte1;
    hdiVerifyRequest.timeout = request->timeout;

    OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralResponse hdiResponse;
    hdiResponse.senseData.resize(sizeof(response->senseData));

    int32_t ret = CheckConnection(dev->connection);
    if (ret != SCSIPERIPHERAL_DDK_SUCCESS) {
        return ret;
    }
    ret = TransToDdkErrCode(g_ddk->Verify16(dev->deviceId, dev->interfaceIndex, hdiVerifyRequest, hdiResponse), __func__);
    if (ret != SCSIPERIPHERAL_DDK_SUCCESS) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "verify16 failed");
        return ret;
    }

    return CopyResponse(hdiResponse, response);
}

int32_t OH_ScsiPeripheral_SynchronizeCache(ScsiPeripheral_Device *dev,const ScsiPeripheral_SyncCacheRequest *request, ScsiPeripheral_Response *response)
{
    EDM_LOGI(MODULE_SCSIPERIPHERAL_DDK, "SynchronizeCache start");
    if (dev == nullptr || request == nullptr || response == nullptr) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "param is null");
        return SCSIPERIPHERAL_DDK_INVALID_PARAMETER;
    }

    OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralSyncCacheRequest hdiRequest;
    hdiRequest.byte1 = request->byte1;
    hdiRequest.control = request->control;
    hdiRequest.timeout = request->timeout;

    OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralResponse hdiResponse;
    hdiResponse.senseData.resize(sizeof(response->senseData));

    int32_t ret = CheckConnection(dev->connection);
    if (ret != SCSIPERIPHERAL_DDK_SUCCESS) {
        return ret;
    }
    ret = TransToDdkErrCode(g_ddk->SynchronizeCache(dev->deviceId, dev->interfaceIndex, hdiRequest, hdiResponse), __func__);
    if (ret != SCSIPERIPHERAL_DDK_SUCCESS) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "synchronize cache failed");
        return ret;
    }

    return CopyResponse(hdiResponse, response);
}

int32_t OH_ScsiPeripheral_Unmap(ScsiPeripheral_Device *dev, const ScsiPeripheral_UnmapRequest *request,
    ScsiPeripheral_Response *response)
{
    EDM_LOGD(MODULE_SCSIPERIPHERAL_DDK, "Unmap start");
    if (dev == nullptr || request == nullptr || request->paramList == nullptr || response == nullptr ||
        !IsMappingSizeValid(request->paramList->size)) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "param is null");
        return SCSIPERIPHERAL_DDK_INVALID_PARAMETER;
    }
    OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralUnmapRequest hdiRequest;
    hdiRequest.byte1 = request->byte1;
    hdiRequest.control = request->control;
    hdiRequest.memMapSize = static_cast<uint32_t>(request->paramList->size);
    hdiRequest.offset = request->paramList->offset;
    hdiRequest.bufferLength = request->paramList->bufferLength;
    hdiRequest.timeout = request->timeout;
    OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralResponse hdiResponse;
    hdiResponse.senseData.resize(sizeof(response->senseData));

    int32_t ret = CheckConnection(dev->connection);
    if (ret != SCSIPERIPHERAL_DDK_SUCCESS) {
        return ret;
    }
    ret = TransToDdkErrCode(g_ddk->Unmap(dev->deviceId, dev->interfaceIndex, hdiRequest, hdiResponse), __func__);
    if (ret !=  SCSIPERIPHERAL_DDK_SUCCESS) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "unmap failed");
        return ret;
    }

    return CopyMappedResponse(hdiResponse, *request->paramList, response);
}

int32_t OH_ScsiPeripheral_StartStopUnit(ScsiPeripheral_Device *dev, const ScsiPeripheral_StartStopRequest *request, ScsiPeripheral_Response *response)
{
    EDM_LOGI(MODULE_SCSIPERIPHERAL_DDK, "StartStopUnit start");
    if (dev == nullptr || request == nullptr || response == nullptr) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "param is null");
        return SCSIPERIPHERAL_DDK_INVALID_PARAMETER;
    }

    OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralStartStopRequest hdiRequest;
    hdiRequest.byte1 = request->byte1;
    hdiRequest.byte4 = request->byte4;
    hdiRequest.control = request->control;
    hdiRequest.timeout = request->timeout;

    OHOS::HDI::Usb::ScsiDdk::V1_0::ScsiPeripheralResponse hdiResponse;
    hdiResponse.senseData.resize(sizeof(response->senseData));

    int32_t ret = CheckConnection(dev->connection);
    if (ret != SCSIPERIPHERAL_DDK_SUCCESS) {
        return ret;
    }
    ret = TransToDdkErrCode(g_ddk->StartStopUnit(dev->deviceId, dev->interfaceIndex, hdiRequest, hdiResponse), __func__);
    if (ret != SCSIPERIPHERAL_DDK_SUCCESS) {
        EDM_LOGE(MODULE_SCSIPERIPHERAL_DDK, "start stop unit failed");
        return ret;
    }

    return CopyResponse(hdiResponse, response);
}

#else

// 服务功能关闭时，公开接口返回当前构建下的操作无效结果。
int32_t OH_ScsiPeripheral_Init(void)
{
    return SCSIPERIPHERAL_DDK_INVALID_OPERATION;
}

int32_t OH_ScsiPeripheral_Release(void)
{
    return SCSIPERIPHERAL_DDK_INVALID_OPERATION;
}

int32_t OH_ScsiPeripheral_Open(uint64_t deviceId, uint8_t interfaceIndex, ScsiPeripheral_Device **dev)
{
    (void)deviceId;
    (void)interfaceIndex;
    (void)dev;
    return SCSIPERIPHERAL_DDK_INVALID_OPERATION;
}

int32_t OH_ScsiPeripheral_Close(ScsiPeripheral_Device **dev)
{
    (void)dev;
    return SCSIPERIPHERAL_DDK_INVALID_OPERATION;
}

int32_t OH_ScsiPeripheral_TestUnitReady(ScsiPeripheral_Device *dev, ScsiPeripheral_TestUnitReadyRequest *request,
    ScsiPeripheral_Response *response)
{
    (void)dev;
    (void)request;
    (void)response;
    return SCSIPERIPHERAL_DDK_INVALID_OPERATION;
}

int32_t OH_ScsiPeripheral_Inquiry(ScsiPeripheral_Device *dev, ScsiPeripheral_InquiryRequest *request,
    ScsiPeripheral_InquiryInfo *inquiryInfo, ScsiPeripheral_Response *response)
{
    (void)dev;
    (void)request;
    (void)inquiryInfo;
    (void)response;
    return SCSIPERIPHERAL_DDK_INVALID_OPERATION;
}

int32_t OH_ScsiPeripheral_ReadCapacity10(ScsiPeripheral_Device *dev, ScsiPeripheral_ReadCapacityRequest *request,
    ScsiPeripheral_CapacityInfo *capacityInfo, ScsiPeripheral_Response *response)
{
    (void)dev;
    (void)request;
    (void)capacityInfo;
    (void)response;
    return SCSIPERIPHERAL_DDK_INVALID_OPERATION;
}

int32_t OH_ScsiPeripheral_RequestSense(ScsiPeripheral_Device *dev, ScsiPeripheral_RequestSenseRequest *request,
    ScsiPeripheral_Response *response)
{
    (void)dev;
    (void)request;
    (void)response;
    return SCSIPERIPHERAL_DDK_INVALID_OPERATION;
}

int32_t OH_ScsiPeripheral_Read10(ScsiPeripheral_Device *dev, ScsiPeripheral_IORequest *request,
    ScsiPeripheral_Response *response)
{
    (void)dev;
    (void)request;
    (void)response;
    return SCSIPERIPHERAL_DDK_INVALID_OPERATION;
}

int32_t OH_ScsiPeripheral_Write10(ScsiPeripheral_Device *dev, ScsiPeripheral_IORequest *request,
    ScsiPeripheral_Response *response)
{
    (void)dev;
    (void)request;
    (void)response;
    return SCSIPERIPHERAL_DDK_INVALID_OPERATION;
}

int32_t OH_ScsiPeripheral_Verify10(ScsiPeripheral_Device *dev, ScsiPeripheral_VerifyRequest *request,
    ScsiPeripheral_Response *response)
{
    (void)dev;
    (void)request;
    (void)response;
    return SCSIPERIPHERAL_DDK_INVALID_OPERATION;
}

int32_t OH_ScsiPeripheral_SendRequestByCdb(ScsiPeripheral_Device *dev, ScsiPeripheral_Request *request,
    ScsiPeripheral_Response *response)
{
    (void)dev;
    (void)request;
    (void)response;
    return SCSIPERIPHERAL_DDK_INVALID_OPERATION;
}

int32_t OH_ScsiPeripheral_CreateDeviceMemMap(ScsiPeripheral_Device *dev, size_t size,
    ScsiPeripheral_DeviceMemMap **devMmap)
{
    (void)dev;
    (void)size;
    (void)devMmap;
    return SCSIPERIPHERAL_DDK_INVALID_OPERATION;
}

int32_t OH_ScsiPeripheral_DestroyDeviceMemMap(ScsiPeripheral_DeviceMemMap *devMmap)
{
    (void)devMmap;
    return SCSIPERIPHERAL_DDK_INVALID_OPERATION;
}

int32_t OH_ScsiPeripheral_ParseBasicSenseInfo(uint8_t *senseData, uint8_t senseDataLen,
    ScsiPeripheral_BasicSenseInfo *senseInfo)
{
    (void)senseData;
    (void)senseDataLen;
    (void)senseInfo;
    return SCSIPERIPHERAL_DDK_INVALID_OPERATION;
}

int32_t OH_ScsiPeripheral_ReadCapacity16(ScsiPeripheral_Device *dev,
    const ScsiPeripheral_ReadCapacity16Request *request,
    ScsiPeripheral_Capacity16Info *capacityInfo,
    ScsiPeripheral_Response *response)
{
    (void)dev;
    (void)request;
    (void)capacityInfo;
    (void)response;
    return SCSIPERIPHERAL_DDK_INVALID_OPERATION;
}

int32_t OH_ScsiPeripheral_Read16(ScsiPeripheral_Device *dev,
    const ScsiPeripheral_IO16Request *request,
    ScsiPeripheral_Response *response)
{
    (void)dev;
    (void)request;
    (void)response;
    return SCSIPERIPHERAL_DDK_INVALID_OPERATION;
}

int32_t OH_ScsiPeripheral_Write16(ScsiPeripheral_Device *dev,
    const ScsiPeripheral_IO16Request *request,
    ScsiPeripheral_Response *response)
{
    (void)dev;
    (void)request;
    (void)response;
    return SCSIPERIPHERAL_DDK_INVALID_OPERATION;
}

int32_t OH_ScsiPeripheral_Verify16(ScsiPeripheral_Device *dev,
    const ScsiPeripheral_Verify16Request *request,
    ScsiPeripheral_Response *response)
{
    (void)dev;
    (void)request;
    (void)response;
    return SCSIPERIPHERAL_DDK_INVALID_OPERATION;
}

int32_t OH_ScsiPeripheral_SynchronizeCache(ScsiPeripheral_Device *dev,
    const ScsiPeripheral_SyncCacheRequest *request,
    ScsiPeripheral_Response *response)
{
    (void)dev;
    (void)request;
    (void)response;
    return SCSIPERIPHERAL_DDK_INVALID_OPERATION;
}

int32_t OH_ScsiPeripheral_Unmap(ScsiPeripheral_Device *dev,
    const ScsiPeripheral_UnmapRequest *request,
    ScsiPeripheral_Response *response)
{
    (void)dev;
    (void)request;
    (void)response;
    return SCSIPERIPHERAL_DDK_INVALID_OPERATION;
}

int32_t OH_ScsiPeripheral_StartStopUnit(ScsiPeripheral_Device *dev,
    const ScsiPeripheral_StartStopRequest *request, ScsiPeripheral_Response *response)
{
    (void)dev;
    (void)request;
    (void)response;
    return SCSIPERIPHERAL_DDK_INVALID_OPERATION;
}

#endif // SCSI 服务功能构建分支结束
