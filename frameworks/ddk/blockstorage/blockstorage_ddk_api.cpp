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

#include "blockstorage_ddk_api.h"
#include "blockstorage_ddk_types.h"

#ifdef ENABLE_EXTERNAL_DEVICE_DDK_SERVICE
#include <atomic>
#include <cerrno>
#include <memory>
#include <limits>
#include <utility>
#include <hdf_log.h>
#include <iproxy_broker.h>
#include <mutex>
#include <new>
#include <securec.h>
#include <string>
#include <sys/mman.h>
#include <unistd.h>
#include <vector>

#include "hilog_wrapper.h"
#include "edm_errors.h"
#include "ipc_error_code.h"
#include "v1_0/block_storage_peripheral_ddk_service.h"

using namespace OHOS;
using namespace OHOS::ExternalDeviceManager;

namespace {
using OHOS::HDI::Usb::BlockstorageDdk::V1_0::IBlockStoragePeripheralDdk;

struct DeathRecipientRegistration {
    sptr<IRemoteObject> remote;
    sptr<IRemoteObject::DeathRecipient> recipient;
};

struct BlockStorageConnection {
    std::atomic<bool> remoteDied{false};
    DeathRecipientRegistration registration;
};

std::mutex g_mutex;
// The application orders Init and Release around in-flight calls.
sptr<IBlockStoragePeripheralDdk> g_ddk;
std::shared_ptr<BlockStorageConnection> g_connection;

} // namespace

struct BlockStorageDevice {
    uint64_t deviceId = 0;
    std::shared_ptr<BlockStorageConnection> connection;
    BlockStorage_CryptoVendorCallback cryptoCb;   // 软件加解密回调
    BlockStorageErrorDetail           lastError;  // 最近一次SCSI错误
    bool cryptoCbSet;       // 是否已注册加解密回调
    uint32_t blockSize;        // 缓存的块大小（用于参数校验）
    int memMapFd;           // 共享内存 fd（由 Open 返回，本进程所有）

    BlockStorageDevice() : cryptoCbSet(false), blockSize(0), memMapFd(-1)
    {
        (void)memset_s(&cryptoCb, sizeof(cryptoCb), 0, sizeof(cryptoCb));
        (void)memset_s(&lastError, sizeof(lastError), 0, sizeof(lastError));
    }
} __attribute__ ((aligned(8)));

static BlockStorage_Device *NewBlockStorageDevice()
{
    return new (std::nothrow) BlockStorage_Device();
}

static void RemoveDeathRecipient(const DeathRecipientRegistration &registration)
{
    if (registration.remote != nullptr && registration.recipient != nullptr) {
        registration.remote->RemoveDeathRecipient(registration.recipient);
    }
}

static bool IsIpcFailure(int32_t ret)
{
    return ret != HDF_SUCCESS && ret != OH_BLOCKSTORAGE_DDK_NO_PERM &&
        ret != OH_BLOCKSTORAGE_DDK_INVALID_PARAMETER &&
        (ret < OH_BLOCKSTORAGE_DDK_DEVICE_NOT_FOUND || ret > OH_BLOCKSTORAGE_DDK_AUTH_FAILED);
}

static int32_t TransToDdkErrCode(int32_t ret)
{
    return ret >= OH_IPC_ERROR_CODE_BASE && ret <= OH_IPC_ERROR_CODE_MAX
        ? OH_BLOCKSTORAGE_DDK_INIT_ERROR : ret;
}

static int32_t ToControlResult(int32_t ret)
{
    return IsIpcFailure(ret) ? OH_BLOCKSTORAGE_DDK_SERVICE_ERROR : ret;
}

static int32_t CheckConnection(const std::shared_ptr<BlockStorageConnection> &connection)
{
    if (connection == nullptr || g_ddk == nullptr) {
        return OH_BLOCKSTORAGE_DDK_INIT_ERROR;
    }
    if (connection->remoteDied.load() || connection != g_connection) {
        return OH_BLOCKSTORAGE_DDK_SERVICE_ERROR;
    }
    return OH_BLOCKSTORAGE_DDK_SUCCESS;
}

static bool CopyStringToArray(const std::string &src, char *dst, size_t dstSize)
{
    if (dst == nullptr || dstSize == 0) {
        return false;
    }
    size_t copyLen = (src.size() < dstSize - 1) ? src.size() : (dstSize - 1);
    errno_t err = memcpy_s(dst, dstSize, src.data(), copyLen);
    if (err != EOK && copyLen > 0) {
        return false;
    }
    dst[copyLen] = '\0';
    return true;
}

static void CopyHdiErrorToApi(const OHOS::HDI::Usb::BlockstorageDdk::V1_0::BlockStorageErrorDetail &hdiErr,
  BlockStorageErrorDetail &apiErr)
{
    apiErr.errorCode = hdiErr.errorCode;
    apiErr.senseKey = hdiErr.senseKey;
    apiErr.asc = hdiErr.asc;
    apiErr.ascq = hdiErr.ascq;
    apiErr.senseKeyStr = nullptr; // 由调用方缓存或忽略
    apiErr.scsiStatus = hdiErr.scsiStatus;
}


namespace BlockStorageHdi = OHOS::HDI::Usb::BlockstorageDdk::V1_0;

static bool IsMappingSizeValid(size_t size)
{
    return size != 0 && size <= UINT32_MAX &&
        size <= static_cast<size_t>(std::numeric_limits<off_t>::max());
}

static bool IsMappedRangeValid(const BlockStorage_DeviceMemMap *data)
{
    return data != nullptr && data->address != nullptr && data->address != MAP_FAILED &&
        IsMappingSizeValid(data->size) && data->bufferLength != 0 && data->offset <= data->size &&
        data->bufferLength <= data->size - data->offset;
}

// 仅为服务端返回的接口错误采集详情，正常设备状态经 response 直接交付。
static int32_t CompleteCommand(BlockStorage_Device *dev, int32_t result,
    const BlockStorageHdi::BlockStorageResponse &source, BlockStorage_Response *response)
{
    result = TransToDdkErrCode(result);
    if (result != OH_BLOCKSTORAGE_DDK_SUCCESS) {
        if (!IsIpcFailure(result) && result != OH_BLOCKSTORAGE_DDK_INIT_ERROR &&
            CheckConnection(dev->connection) == OH_BLOCKSTORAGE_DDK_SUCCESS) {
            BlockStorageHdi::BlockStorageErrorDetail detail{};
            if (g_ddk->GetLastError(dev->deviceId, detail) == HDF_SUCCESS) {
                CopyHdiErrorToApi(detail, dev->lastError);
            }
        }
        return ToControlResult(result);
    }
    BlockStorage_Response output{};
    const size_t senseLength = source.sbLenWr;
    if (senseLength > source.senseData.size() || senseLength > sizeof(output.senseData) ||
        (senseLength != 0 && memcpy_s(output.senseData, sizeof(output.senseData),
        source.senseData.data(), senseLength) != EOK)) {
        return OH_BLOCKSTORAGE_DDK_MEMORY_ERROR;
    }
    output.status = source.status;
    output.maskedStatus = source.maskedStatus;
    output.msgStatus = source.msgStatus;
    output.sbLenWr = source.sbLenWr;
    output.hostStatus = source.hostStatus;
    output.driverStatus = source.driverStatus;
    output.resId = source.resId;
    output.duration = source.duration;
    output.transferredLength = source.transferredLength;
    *response = output;
    return OH_BLOCKSTORAGE_DDK_SUCCESS;
}

static int32_t ValidateCommand(BlockStorage_Device *dev, BlockStorage_Response *response)
{
    if (dev == nullptr || response == nullptr) {
        return OH_BLOCKSTORAGE_DDK_INVALID_PARAMETER;
    }
    return CheckConnection(dev->connection);
}

class BlockStorageDeathRecipient : public IRemoteObject::DeathRecipient {
public:
    explicit BlockStorageDeathRecipient(const std::shared_ptr<BlockStorageConnection> &connection)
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
            // Init handles a pending registration. The callback leaves g_ddk valid for in-flight IPC.
            if (g_connection == connection) {
                detached = std::exchange(registration, {});
            }
        }
        RemoveDeathRecipient(detached);
    }

private:
    std::weak_ptr<BlockStorageConnection> connection_;
};

int32_t OH_BlockStorage_Init(void)
{
    if (CheckConnection(g_connection) == OH_BLOCKSTORAGE_DDK_SUCCESS) {
        return ToControlResult(g_ddk->Init());
    }

    auto proxy = IBlockStoragePeripheralDdk::Get();
    if (proxy == nullptr) {
        return OH_BLOCKSTORAGE_DDK_SERVICE_ERROR;
    }
    auto remote = OHOS::HDI::hdi_objcast<IBlockStoragePeripheralDdk>(proxy);
    if (remote == nullptr) {
        return OH_BLOCKSTORAGE_DDK_SERVICE_ERROR;
    }
    int32_t result = ToControlResult(proxy->Init());
    if (result != OH_BLOCKSTORAGE_DDK_SUCCESS) {
        return result;
    }
    std::shared_ptr<BlockStorageConnection> connection(new (std::nothrow) BlockStorageConnection());
    if (connection == nullptr) {
        return OH_BLOCKSTORAGE_DDK_MEMORY_ERROR;
    }
    auto &registration = connection->registration;
    registration.remote = std::move(remote);
    registration.recipient = new (std::nothrow) BlockStorageDeathRecipient(connection);
    if (registration.recipient == nullptr) {
        return OH_BLOCKSTORAGE_DDK_MEMORY_ERROR;
    }
    if (!registration.remote->AddDeathRecipient(registration.recipient)) {
        return OH_BLOCKSTORAGE_DDK_SERVICE_ERROR;
    }

    DeathRecipientRegistration detached;
    sptr<IBlockStoragePeripheralDdk> oldDdk;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        if (connection->remoteDied.load()) {
            detached = std::exchange(registration, {});
            result = OH_BLOCKSTORAGE_DDK_SERVICE_ERROR;
        } else {
            oldDdk = std::exchange(g_ddk, std::move(proxy));
            g_connection = std::move(connection);
        }
    }
    RemoveDeathRecipient(detached);
    return result;
}

int32_t OH_BlockStorage_Release(void)
{
    auto connection = g_connection;
    int32_t result = CheckConnection(connection);
    if (connection == nullptr) {
        return result;
    }
    if (result == OH_BLOCKSTORAGE_DDK_SUCCESS) {
        result = ToControlResult(g_ddk->Release());
    }
    DeathRecipientRegistration detached;
    sptr<IBlockStoragePeripheralDdk> oldDdk;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        detached = std::exchange(connection->registration, {});
        oldDdk = std::exchange(g_ddk, {});
        g_connection.reset();
    }
    RemoveDeathRecipient(detached);
    return result;
}

int32_t OH_BlockStorage_Open(uint64_t deviceId, BlockStorage_Device **dev)
{
    auto connection = g_connection;
    auto proxy = g_ddk;
    int32_t result = CheckConnection(connection);
    if (result != OH_BLOCKSTORAGE_DDK_SUCCESS) {
        return result;
    }
    if (dev == nullptr) {
        return OH_BLOCKSTORAGE_DDK_DEVICE_NOT_FOUND;
    }
    std::unique_ptr<BlockStorage_Device> device(NewBlockStorageDevice());
    if (device == nullptr) {
        return OH_BLOCKSTORAGE_DDK_MEMORY_ERROR;
    }
    // Device Manager and HDI use different layouts for the same USB address.
    uint32_t busNum = static_cast<uint32_t>((deviceId >> 48) & 0xFFFF);
    uint32_t devAddr = static_cast<uint32_t>((deviceId >> 32) & 0xFFFF);
    device->deviceId = (static_cast<uint64_t>(busNum) << 32) | devAddr;
    device->connection = connection;

    int memMapFd = -1;
    result = proxy->Open(device->deviceId, memMapFd);
    bool invalidReply = result == HDF_SUCCESS && memMapFd < 0;
    if (result != HDF_SUCCESS || invalidReply) {
        if (memMapFd >= 0) {
            close(memMapFd);
        }
        if ((invalidReply || IsIpcFailure(result)) && CheckConnection(connection) == OH_BLOCKSTORAGE_DDK_SUCCESS) {
            int32_t closeResult = proxy->Close(device->deviceId);
            if (closeResult != HDF_SUCCESS && closeResult != OH_BLOCKSTORAGE_DDK_DEVICE_NOT_FOUND) {
                EDM_LOGE(MODULE_BLOCKSTORAGE_DDK, "Open cleanup failed, result=%{public}d", closeResult);
            }
        }
        return invalidReply ? OH_BLOCKSTORAGE_DDK_SERVICE_ERROR : ToControlResult(result);
    }

    device->memMapFd = memMapFd;
    *dev = device.release();
    return OH_BLOCKSTORAGE_DDK_SUCCESS;
}

int32_t OH_BlockStorage_Close(BlockStorage_Device **dev)
{
    if (dev == nullptr || *dev == nullptr) {
        return OH_BLOCKSTORAGE_DDK_DEVICE_NOT_FOUND;
    }
    auto *device = *dev;
    auto connection = device->connection;
    if (connection == nullptr || !connection->remoteDied.load()) {
        int32_t result = CheckConnection(connection);
        if (result != OH_BLOCKSTORAGE_DDK_SUCCESS) {
            return result;
        }
        auto proxy = g_ddk;
        result = ToControlResult(proxy->Close(device->deviceId));
        if (result != OH_BLOCKSTORAGE_DDK_SUCCESS && result != OH_BLOCKSTORAGE_DDK_DEVICE_NOT_FOUND) {
            return result;
        }
    }

    int32_t result = OH_BLOCKSTORAGE_DDK_SUCCESS;
    if (device->memMapFd >= 0 && close(device->memMapFd) != 0) {
        EDM_LOGW(MODULE_BLOCKSTORAGE_DDK, "close memMapFd failed, errno=%{public}d", errno);
        result = OH_BLOCKSTORAGE_DDK_IO_ERROR;
    }
    delete device;
    *dev = nullptr;
    return result;
}

int32_t OH_BlockStorage_GetDeviceInfo(BlockStorage_Device *dev, BlockStorageDeviceInfo *info)
{
    EDM_LOGI(MODULE_BLOCKSTORAGE_DDK, "OH_BlockStorage_GetDeviceInfo enter");
    if (g_ddk == nullptr) {
        EDM_LOGE(MODULE_BLOCKSTORAGE_DDK, "g_ddk is null, not initialized");
        return OH_BLOCKSTORAGE_DDK_INIT_ERROR;
    }
    if (dev == nullptr || info == nullptr) {
        EDM_LOGE(MODULE_BLOCKSTORAGE_DDK, "dev or info parameter is null");
        return OH_BLOCKSTORAGE_DDK_DEVICE_NOT_FOUND;
    }

    OHOS::HDI::Usb::BlockstorageDdk::V1_0::BlockStorageDeviceInfo hdiInfo;
    int32_t connectionResult = CheckConnection(dev->connection);
    if (connectionResult != OH_BLOCKSTORAGE_DDK_SUCCESS) {
        return connectionResult;
    }
    auto proxy = g_ddk;
    int32_t ret = ToControlResult(TransToDdkErrCode(proxy->GetDeviceInfo(dev->deviceId, hdiInfo)));
    if (ret != OH_BLOCKSTORAGE_DDK_SUCCESS) {
        EDM_LOGE(MODULE_BLOCKSTORAGE_DDK, "GetDeviceInfo IPC call failed, ret=%{public}d", ret);
        return ret;
    }

    // Map HDI struct to public C struct
    CopyStringToArray(hdiInfo.vendorId, info->vendorId, sizeof(info->vendorId));
    CopyStringToArray(hdiInfo.productId, info->productId, sizeof(info->productId));
    CopyStringToArray(hdiInfo.serialNumber, info->serialNumber, sizeof(info->serialNumber));
    CopyStringToArray(hdiInfo.firmwareRev, info->firmwareRev, sizeof(info->firmwareRev));
    CopyStringToArray(hdiInfo.scsiVersion, info->scsiVersion, sizeof(info->scsiVersion));
    info->deviceType = hdiInfo.deviceType;
    info->blockCount = hdiInfo.blockCount;
    info->blockSize = hdiInfo.blockSize;
    info->maxTransferBlocks = hdiInfo.maxTransferBlocks;
    info->capabilities = hdiInfo.capabilities;

    EDM_LOGI(MODULE_BLOCKSTORAGE_DDK, "OH_BlockStorage_GetDeviceInfo success, blocks=%{public}llu bs=%{public}u caps=0x%{public}X",
        (unsigned long long)info->blockCount, info->blockSize, info->capabilities);
    return OH_BLOCKSTORAGE_DDK_SUCCESS;
}

int32_t OH_BlockStorage_ReadCapacity(BlockStorage_Device *dev, uint64_t *blockCount,
    uint32_t *blockSize, BlockStorage_Response *response)
{
    int32_t result = ValidateCommand(dev, response);
    if (result != OH_BLOCKSTORAGE_DDK_SUCCESS) {
        return result;
    }
    if (blockCount == nullptr || blockSize == nullptr) {
        return OH_BLOCKSTORAGE_DDK_INVALID_PARAMETER;
    }
    uint64_t count = 0;
    uint32_t size = 0;
    BlockStorageHdi::BlockStorageResponse reply{};
    result = g_ddk->ReadCapacity(dev->deviceId, count, size, reply);
    result = CompleteCommand(dev, result, reply, response);
    if (result == OH_BLOCKSTORAGE_DDK_SUCCESS && reply.status == 0 && count != 0 && size != 0 &&
        reply.resId >= 0) {
        const uint64_t submitted = static_cast<uint64_t>(reply.transferredLength) + reply.resId;
        if ((submitted == 8 && reply.transferredLength >= 8) ||
            (submitted == 32 && reply.transferredLength >= 12)) {
            *blockCount = count;
            *blockSize = size;
            dev->blockSize = size;
        }
    }
    return result;
}


static int32_t TransferMappedBlocks(BlockStorage_Device *dev, uint64_t lba, uint32_t count,
    BlockStorage_DeviceMemMap *data, BlockStorage_Response *response, bool isRead)
{
    int32_t result = ValidateCommand(dev, response);
    if (result != OH_BLOCKSTORAGE_DDK_SUCCESS) {
        return result;
    }
    const uint64_t bytes = static_cast<uint64_t>(count) * dev->blockSize;
    if (!IsMappedRangeValid(data) || count == 0 || dev->blockSize == 0 || bytes > UINT32_MAX ||
        data->bufferLength != bytes) {
        return OH_BLOCKSTORAGE_DDK_INVALID_PARAMETER;
    }
    auto *payload = data->address + data->offset;
    if (!isRead && dev->cryptoCbSet && dev->cryptoCb.encrypt != nullptr) {
        std::unique_ptr<uint8_t[]> encrypted(new (std::nothrow) uint8_t[data->bufferLength]);
        if (encrypted == nullptr) {
            return OH_BLOCKSTORAGE_DDK_MEMORY_ERROR;
        }
        uint32_t actual = 0;
        result = dev->cryptoCb.encrypt(
            payload, data->bufferLength, encrypted.get(), data->bufferLength, &actual, lba, dev->cryptoCb.context);
        if (result != 0 || actual != data->bufferLength) {
            return OH_BLOCKSTORAGE_DDK_CRYPTO_ERROR;
        }
        if (memcpy_s(payload, data->bufferLength, encrypted.get(), actual) != EOK) {
            return OH_BLOCKSTORAGE_DDK_MEMORY_ERROR;
        }
    }
    BlockStorageHdi::BlockStorageIORequest request{};
    request.lba = lba;
    request.count = count;
    request.memMapSize = static_cast<uint32_t>(data->size);
    request.offset = data->offset;
    request.bufferLength = data->bufferLength;
    BlockStorageHdi::BlockStorageResponse reply{};
    result = isRead ? g_ddk->Read(dev->deviceId, request, reply) : g_ddk->Write(dev->deviceId, request, reply);
    BlockStorage_Response delivered{};
    result = CompleteCommand(dev, result, reply, &delivered);
    if (result != OH_BLOCKSTORAGE_DDK_SUCCESS) {
        return result;
    }
    if (reply.transferredLength > data->bufferLength) {
        return OH_BLOCKSTORAGE_DDK_MEMORY_ERROR;
    }
    if (isRead && reply.transferredLength != 0 && dev->cryptoCbSet && dev->cryptoCb.decrypt != nullptr) {
        std::unique_ptr<uint8_t[]> decrypted(new (std::nothrow) uint8_t[reply.transferredLength]);
        if (decrypted == nullptr) {
            return OH_BLOCKSTORAGE_DDK_MEMORY_ERROR;
        }
        uint32_t actual = 0;
        result = dev->cryptoCb.decrypt(payload, reply.transferredLength, decrypted.get(), reply.transferredLength,
            &actual, lba, dev->cryptoCb.context);
        if (result != 0 || actual != reply.transferredLength) {
            return OH_BLOCKSTORAGE_DDK_CRYPTO_ERROR;
        }
        if (memcpy_s(payload, data->bufferLength, decrypted.get(), actual) != EOK) {
            return OH_BLOCKSTORAGE_DDK_MEMORY_ERROR;
        }
    }
    *response = delivered;
    data->transferredLength = delivered.transferredLength;
    return OH_BLOCKSTORAGE_DDK_SUCCESS;
}

int32_t OH_BlockStorage_Read(BlockStorage_Device *dev, uint64_t lba, uint32_t count,
    BlockStorage_DeviceMemMap *data, BlockStorage_Response *response)
{
    return TransferMappedBlocks(dev, lba, count, data, response, true);
}

int32_t OH_BlockStorage_Write(BlockStorage_Device *dev, uint64_t lba, uint32_t count,
    BlockStorage_DeviceMemMap *data, BlockStorage_Response *response)
{
    return TransferMappedBlocks(dev, lba, count, data, response, false);
}

int32_t OH_BlockStorage_Sync(BlockStorage_Device *dev, BlockStorage_Response *response)
{
    int32_t result = ValidateCommand(dev, response);
    if (result != OH_BLOCKSTORAGE_DDK_SUCCESS) {
        return result;
    }

    BlockStorageHdi::BlockStorageResponse reply{};
    result = g_ddk->Sync(dev->deviceId, reply);
    return CompleteCommand(dev, result, reply, response);
}

int32_t OH_BlockStorage_Discard(BlockStorage_Device *dev, uint64_t lba, uint32_t count, BlockStorage_Response *response)
{
    int32_t result = ValidateCommand(dev, response);
    if (result != OH_BLOCKSTORAGE_DDK_SUCCESS) {
        return result;
    }
    if (count == 0) {
        return OH_BLOCKSTORAGE_DDK_INVALID_PARAMETER;
    }

    BlockStorageHdi::BlockStorageResponse reply{};
    result = g_ddk->Discard(dev->deviceId, lba, count, reply);
    return CompleteCommand(dev, result, reply, response);
}

int32_t OH_BlockStorage_SetCryptoVendorCallback( BlockStorage_Device *dev, const BlockStorage_CryptoVendorCallback *callback)
{
    EDM_LOGI(MODULE_BLOCKSTORAGE_DDK, "OH_BlockStorage_SetCryptoVendorCallback enter");
    if (dev == nullptr) {
        EDM_LOGE(MODULE_BLOCKSTORAGE_DDK, "dev parameter is null");
        return OH_BLOCKSTORAGE_DDK_DEVICE_NOT_FOUND;
    }
    if (dev->memMapFd < 0) {
        EDM_LOGE(MODULE_BLOCKSTORAGE_DDK, "device not opened");
        return OH_BLOCKSTORAGE_DDK_INIT_ERROR;
    }

    if (callback == nullptr) {
        // Unregister
        (void)memset_s(&dev->cryptoCb, sizeof(dev->cryptoCb), 0, sizeof(dev->cryptoCb));
        dev->cryptoCbSet = false;
        EDM_LOGI(MODULE_BLOCKSTORAGE_DDK, "OH_BlockStorage_SetCryptoVendorCallback unregistered");
    } else {
        // Register
        (void)memcpy_s(&dev->cryptoCb, sizeof(dev->cryptoCb), callback, sizeof(*callback));
        dev->cryptoCbSet = true;
        EDM_LOGI(MODULE_BLOCKSTORAGE_DDK, "OH_BlockStorage_SetCryptoVendorCallback registered");
    }
    return OH_BLOCKSTORAGE_DDK_SUCCESS;
}

int32_t OH_BlockStorage_CreateDeviceMemMap(BlockStorage_Device *dev, size_t size,
    BlockStorage_DeviceMemMap **devMmap)
{
    EDM_LOGI(MODULE_BLOCKSTORAGE_DDK, "OH_BlockStorage_CreateDeviceMemMap enter, size=%{public}zu", size);
    if (dev == nullptr || devMmap == nullptr) {
        EDM_LOGE(MODULE_BLOCKSTORAGE_DDK, "dev or devMmap is null");
        return OH_BLOCKSTORAGE_DDK_DEVICE_NOT_FOUND;
    }
    if (dev->memMapFd < 0) {
        EDM_LOGE(MODULE_BLOCKSTORAGE_DDK, "device not opened, shared memory unavailable");
        return OH_BLOCKSTORAGE_DDK_DEVICE_NOT_FOUND;
    }
    if (!IsMappingSizeValid(size)) {
        EDM_LOGE(MODULE_BLOCKSTORAGE_DDK, "size is 0");
        return OH_BLOCKSTORAGE_DDK_INVALID_PARAMETER;
    }

    // 必须与服务端映射的 backing file 大小一致，服务端会 fstat 校验以防 SIGBUS
    if (ftruncate(dev->memMapFd, static_cast<off_t>(size)) != 0) {
        EDM_LOGE(MODULE_BLOCKSTORAGE_DDK, "ftruncate failed, fd=%{public}d size=%{public}zu errno=%{public}d",
            dev->memMapFd, size, errno);
        return OH_BLOCKSTORAGE_DDK_MEMORY_ERROR;
    }

    auto buffer = static_cast<uint8_t *>(mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED, dev->memMapFd, 0));
    if (buffer == MAP_FAILED) {
        EDM_LOGE(MODULE_BLOCKSTORAGE_DDK, "mmap failed, fd=%{public}d size=%{public}zu errno=%{public}d",
            dev->memMapFd, size, errno);
        return OH_BLOCKSTORAGE_DDK_MEMORY_ERROR;
    }

    *devMmap = new (std::nothrow) BlockStorage_DeviceMemMap({buffer, size, 0, static_cast<uint32_t>(size), 0});
    if (*devMmap == nullptr) {
        EDM_LOGE(MODULE_BLOCKSTORAGE_DDK, "alloc BlockStorage_DeviceMemMap failed");
        (void)munmap(buffer, size);
        return OH_BLOCKSTORAGE_DDK_MEMORY_ERROR;
    }

    EDM_LOGI(MODULE_BLOCKSTORAGE_DDK, "OH_BlockStorage_CreateDeviceMemMap success, size=%{public}zu", size);
    return OH_BLOCKSTORAGE_DDK_SUCCESS;
}

int32_t OH_BlockStorage_DestroyDeviceMemMap(BlockStorage_DeviceMemMap *devMmap)
{
    EDM_LOGI(MODULE_BLOCKSTORAGE_DDK, "OH_BlockStorage_DestroyDeviceMemMap enter");
    if (devMmap == nullptr) {
        EDM_LOGE(MODULE_BLOCKSTORAGE_DDK, "devMmap is null");
        return OH_BLOCKSTORAGE_DDK_DEVICE_NOT_FOUND;
    }

    if (devMmap->address != nullptr && munmap(devMmap->address, devMmap->size) != 0) {
        EDM_LOGE(MODULE_BLOCKSTORAGE_DDK, "munmap failed, errno=%{public}d", errno);
        return OH_BLOCKSTORAGE_DDK_MEMORY_ERROR;
    }
    delete devMmap;
    return OH_BLOCKSTORAGE_DDK_SUCCESS;
}

int32_t OH_BlockStorage_SendSecurityCommand(BlockStorage_Device *dev, bool isIn, uint8_t securityProtocol,
    uint16_t spSpecific, bool inc512, BlockStorage_DeviceMemMap *data, BlockStorage_Response *response)
{
    int32_t result = ValidateCommand(dev, response);
    if (result != OH_BLOCKSTORAGE_DDK_SUCCESS) {
        return result;
    }
    if (!IsMappedRangeValid(data) || (inc512 && data->bufferLength % 512 != 0)) {
        return OH_BLOCKSTORAGE_DDK_INVALID_PARAMETER;
    }
    BlockStorageHdi::BlockStorageResponse reply{};
    result = g_ddk->SendSecurityCommand(dev->deviceId, isIn, securityProtocol, spSpecific, inc512,
        static_cast<uint32_t>(data->size), data->offset, data->bufferLength, reply);
    BlockStorage_Response output{};
    result = CompleteCommand(dev, result, reply, &output);
    if (result == OH_BLOCKSTORAGE_DDK_SUCCESS) {
        if (output.transferredLength > data->bufferLength) {
            return OH_BLOCKSTORAGE_DDK_MEMORY_ERROR;
        }
        *response = output;
        data->transferredLength = output.transferredLength;
    }
    return result;
}

int32_t OH_BlockStorage_GetLastError(BlockStorage_Device *dev, BlockStorageErrorDetail *errorDetail)
{
    if (dev == nullptr || errorDetail == nullptr) {
        if (errorDetail != nullptr) {
            (void)memset_s(errorDetail, sizeof(*errorDetail), 0, sizeof(*errorDetail));
        }
        return OH_BLOCKSTORAGE_DDK_SUCCESS;
    }
    (void)memcpy_s(errorDetail, sizeof(*errorDetail), &dev->lastError, sizeof(dev->lastError));
    return OH_BLOCKSTORAGE_DDK_SUCCESS;
}

int32_t OH_BlockStorage_Eject(BlockStorage_Device *dev, BlockStorage_Response *response)
{
    int32_t result = ValidateCommand(dev, response);
    if (result != OH_BLOCKSTORAGE_DDK_SUCCESS) {
        return result;
    }

    BlockStorageHdi::BlockStorageResponse reply{};
    result = g_ddk->Eject(dev->deviceId, reply);
    return CompleteCommand(dev, result, reply, response);
}


int32_t OH_BlockStorage_StartStopUnit(BlockStorage_Device *dev,
    const BlockStorage_StartStopRequest *request, BlockStorage_Response *response)
{
    int32_t result = ValidateCommand(dev, response);
    if (result != OH_BLOCKSTORAGE_DDK_SUCCESS) {
        return result;
    }
    if (request == nullptr) {
        return OH_BLOCKSTORAGE_DDK_INVALID_PARAMETER;
    }
    BlockStorageHdi::BlockStorageStartStopRequest control{};
    control.byte1 = request->byte1;
    control.byte4 = request->byte4;
    control.control = request->control;
    control.timeout = request->timeout;
    BlockStorageHdi::BlockStorageResponse reply{};
    result = g_ddk->StartStopUnit(dev->deviceId, control, reply);
    return CompleteCommand(dev, result, reply, response);
}

#else

int32_t OH_BlockStorage_Init(void)
{
    return OH_BLOCKSTORAGE_DDK_NOT_SUPPORTED;
}

int32_t OH_BlockStorage_Release(void)
{
    return OH_BLOCKSTORAGE_DDK_NOT_SUPPORTED;
}

int32_t OH_BlockStorage_Open(uint64_t, BlockStorage_Device **)
{
    return OH_BLOCKSTORAGE_DDK_NOT_SUPPORTED;
}

int32_t OH_BlockStorage_Close(BlockStorage_Device **)
{
    return OH_BLOCKSTORAGE_DDK_NOT_SUPPORTED;
}

int32_t OH_BlockStorage_GetDeviceInfo(BlockStorage_Device *, BlockStorageDeviceInfo *)
{
    return OH_BLOCKSTORAGE_DDK_NOT_SUPPORTED;
}

int32_t OH_BlockStorage_ReadCapacity(BlockStorage_Device *, uint64_t *, uint32_t *, BlockStorage_Response *)
{
    return OH_BLOCKSTORAGE_DDK_NOT_SUPPORTED;
}

int32_t OH_BlockStorage_Read(
    BlockStorage_Device *, uint64_t, uint32_t, BlockStorage_DeviceMemMap *, BlockStorage_Response *)
{
    return OH_BLOCKSTORAGE_DDK_NOT_SUPPORTED;
}

int32_t OH_BlockStorage_Write(
    BlockStorage_Device *, uint64_t, uint32_t, BlockStorage_DeviceMemMap *, BlockStorage_Response *)
{
    return OH_BLOCKSTORAGE_DDK_NOT_SUPPORTED;
}

int32_t OH_BlockStorage_Sync(BlockStorage_Device *, BlockStorage_Response *)
{
    return OH_BLOCKSTORAGE_DDK_NOT_SUPPORTED;
}

int32_t OH_BlockStorage_Discard(BlockStorage_Device *, uint64_t, uint32_t, BlockStorage_Response *)
{
    return OH_BLOCKSTORAGE_DDK_NOT_SUPPORTED;
}

int32_t OH_BlockStorage_SetCryptoVendorCallback(BlockStorage_Device *, const BlockStorage_CryptoVendorCallback *)
{
    return OH_BLOCKSTORAGE_DDK_NOT_SUPPORTED;
}

int32_t OH_BlockStorage_CreateDeviceMemMap(BlockStorage_Device *, size_t, BlockStorage_DeviceMemMap **)
{
    return OH_BLOCKSTORAGE_DDK_NOT_SUPPORTED;
}

int32_t OH_BlockStorage_DestroyDeviceMemMap(BlockStorage_DeviceMemMap *)
{
    return OH_BLOCKSTORAGE_DDK_NOT_SUPPORTED;
}

int32_t OH_BlockStorage_SendSecurityCommand(
    BlockStorage_Device *, bool, uint8_t, uint16_t, bool, BlockStorage_DeviceMemMap *, BlockStorage_Response *)
{
    return OH_BLOCKSTORAGE_DDK_NOT_SUPPORTED;
}

int32_t OH_BlockStorage_GetLastError(BlockStorage_Device *, BlockStorageErrorDetail *)
{
    return OH_BLOCKSTORAGE_DDK_NOT_SUPPORTED;
}

int32_t OH_BlockStorage_Eject(BlockStorage_Device *, BlockStorage_Response *)
{
    return OH_BLOCKSTORAGE_DDK_NOT_SUPPORTED;
}

int32_t OH_BlockStorage_StartStopUnit(
    BlockStorage_Device *, const BlockStorage_StartStopRequest *, BlockStorage_Response *)
{
    return OH_BLOCKSTORAGE_DDK_NOT_SUPPORTED;
}

#endif // ENABLE_EXTERNAL_DEVICE_DDK_SERVICE
