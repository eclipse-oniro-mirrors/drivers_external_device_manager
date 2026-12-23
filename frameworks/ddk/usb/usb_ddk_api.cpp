/*
 * Copyright (c) 2023-2026 Huawei Device Co., Ltd.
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

#include "usb_ddk_api.h"
#include <cerrno>
#include <iproxy_broker.h>
#include <memory.h>
#include <mutex>
#include <new>
#include <securec.h>
#include <shared_mutex>
#include <sys/mman.h>
#include <unistd.h>
#include <vector>
#include <unordered_map>

#include "edm_errors.h"
#include "hilog_wrapper.h"
#include "ddk_emulator_utils.h"
#include "usb_config_desc_parser.h"
#include "usb_ddk_types.h"
#include "v1_1/iusb_ddk.h"
#include "v1_2/iusb_ddk.h"

using namespace OHOS::ExternalDeviceManager;
namespace {
OHOS::sptr<OHOS::HDI::Usb::Ddk::V1_1::IUsbDdk> g_ddk = nullptr;
std::unordered_map<int32_t, int32_t> g_errorMap = {
    {HDF_SUCCESS, USB_DDK_SUCCESS},
    {HDF_ERR_NOT_SUPPORT, USB_DDK_INVALID_OPERATION},
    {HDF_FAILURE, USB_DDK_INVALID_OPERATION},
    {HDF_ERR_INVALID_OBJECT, USB_DDK_INVALID_OPERATION},
    {HDF_ERR_INVALID_PARAM, USB_DDK_INVALID_PARAMETER},
    {HDF_ERR_BAD_FD, USB_DDK_INVALID_PARAMETER},
    {HDF_ERR_NOPERM, USB_DDK_NO_PERM},
    {HDF_DEV_ERR_NO_MEMORY, USB_DDK_MEMORY_ERROR},
    {HDF_DEV_ERR_NO_DEVICE, USB_DDK_INVALID_OPERATION},
    {HDF_ERR_MALLOC_FAIL, USB_DDK_MEMORY_ERROR},
    {HDF_ERR_OUT_OF_RANGE, USB_DDK_MEMORY_ERROR},
    {HDF_ERR_IO, USB_DDK_IO_FAILED},
    {HDF_ERR_TIMEOUT, USB_DDK_TIMEOUT}
};
std::unordered_map<uint8_t*, int32_t> g_fdMap;
static std::shared_mutex g_mutex;
static std::shared_mutex g_fdMapMutex;
static std::mutex g_lifecycleMutex;
#ifdef ENABLE_EXTERNAL_DEVICE_DDK_SERVICE
static bool g_initialized = false;
static OHOS::sptr<OHOS::IRemoteObject::DeathRecipient> g_ddkRecipient = nullptr;
std::unordered_map<uint8_t*, size_t> g_bufferSizeMap;
constexpr uint8_t USB_DDK_ENDPOINT_DIR_MASK = 0x80;
constexpr uint8_t USB_DDK_DIR_IN = 0x80;

OHOS::sptr<OHOS::HDI::Usb::Ddk::V1_1::IUsbDdk> GetDdk()
{
    std::shared_lock<std::shared_mutex> lock(g_mutex);
    return g_ddk;
}

class UsbDdkDeathRecipient : public OHOS::IRemoteObject::DeathRecipient {
public:
    void OnRemoteDied(const OHOS::wptr<OHOS::IRemoteObject> &remote) override;
};

static void UnregisterDeathRecipient(const OHOS::sptr<OHOS::HDI::Usb::Ddk::V1_1::IUsbDdk> &ddk,
    const OHOS::sptr<OHOS::IRemoteObject::DeathRecipient> &recipient)
{
    if (ddk == nullptr || recipient == nullptr) {
        return;
    }
    OHOS::sptr<OHOS::IRemoteObject> remoteObject =
        OHOS::HDI::hdi_objcast<OHOS::HDI::Usb::Ddk::V1_1::IUsbDdk>(ddk);
    if (remoteObject != nullptr) {
        remoteObject->RemoveDeathRecipient(recipient);
    }
}

void UsbDdkDeathRecipient::OnRemoteDied(const OHOS::wptr<OHOS::IRemoteObject> &remote)
{
    (void)remote;
    OHOS::sptr<OHOS::HDI::Usb::Ddk::V1_1::IUsbDdk> ddk = nullptr;
    OHOS::sptr<OHOS::IRemoteObject::DeathRecipient> recipient = nullptr;
    {
        std::unique_lock<std::shared_mutex> lock(g_mutex);
        EDM_LOGW(MODULE_USB_DDK, "usb ddk remote died");
        g_initialized = false;
        if (g_ddk == nullptr) {
            return;
        }
        ddk = g_ddk;
        recipient = g_ddkRecipient;
        g_ddkRecipient.clear();
        g_ddk.clear();
    }
    {
        std::unordered_map<uint8_t*, int32_t> fdMap;
        std::unordered_map<uint8_t*, size_t> bufferSizeMap;
        std::unique_lock<std::shared_mutex> lock(g_fdMapMutex);
        fdMap.swap(g_fdMap);
        for (const auto& fdPair : fdMap) {
            if (fdPair.second != -1) {
                close(fdPair.second);
            }
        }
        bufferSizeMap.swap(g_bufferSizeMap);
        for (const auto& bufPair : bufferSizeMap) {
            munmap(bufPair.first, bufPair.second);
        }
    }

    UnregisterDeathRecipient(ddk, recipient);
    EDM_LOGW(MODULE_USB_DDK, "remove death recipient success");
}
#endif
} // namespace

#ifdef ENABLE_EXTERNAL_DEVICE_DDK_SERVICE
static int32_t TransToUsbCode(int32_t ret, int32_t defaultCode = USB_DDK_SUCCESS)
{
    if ((g_errorMap.find(ret) != g_errorMap.end())) {
        return g_errorMap[ret];
    } else if (defaultCode != USB_DDK_SUCCESS) {
        return defaultCode;
    } else {
        return ret;
    }
}
#endif

int32_t OH_Usb_Init(void)
{
    if (IsEmulatorNotSupported(MODULE_USB_DDK)) {
        return DDK_EMULATOR_NOT_SUPPORT;
    }
#ifdef ENABLE_EXTERNAL_DEVICE_DDK_SERVICE
    std::lock_guard<std::mutex> lifecycleLock(g_lifecycleMutex);
    {
        std::shared_lock<std::shared_mutex> lock(g_mutex);
        if (g_initialized && g_ddk != nullptr) {
            EDM_LOGW(MODULE_USB_DDK, "already initialized");
            return USB_DDK_SUCCESS;
        }
    }

    OHOS::sptr<OHOS::HDI::Usb::Ddk::V1_1::IUsbDdk> ddk = OHOS::HDI::Usb::Ddk::V1_1::IUsbDdk::Get();
    if (ddk == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "get ddk failed");
        return USB_DDK_INVALID_OPERATION;
    }

    OHOS::sptr<OHOS::IRemoteObject::DeathRecipient> recipient = new UsbDdkDeathRecipient();
    OHOS::sptr<OHOS::IRemoteObject> remoteObject =
        OHOS::HDI::hdi_objcast<OHOS::HDI::Usb::Ddk::V1_1::IUsbDdk>(ddk);
    if (remoteObject == nullptr || !remoteObject->AddDeathRecipient(recipient)) {
        EDM_LOGE(MODULE_USB_DDK, "add death recipient failed");
        recipient.clear();
    }

    int32_t ret = TransToUsbCode(ddk->Init());
    if (ret != USB_DDK_SUCCESS) {
        // Init failed: revoke the newly registered death recipient and do not keep the handle,
        // otherwise the next OH_Usb_Init would register another recipient and leak the previous one.
        if (remoteObject != nullptr) {
            remoteObject->RemoveDeathRecipient(recipient);
        }
        {
            std::unique_lock<std::shared_mutex> lock(g_mutex);
            g_ddk = ddk;
            g_ddkRecipient.clear();
        }
        return ret;
    }
    {
        std::unique_lock<std::shared_mutex> lock(g_mutex);
        g_ddk = ddk;
        g_ddkRecipient = recipient;
        g_initialized = true;
    }

    return USB_DDK_SUCCESS;
#else
    return USB_DDK_INVALID_OPERATION;
#endif
}

void OH_Usb_Release(void)
{
    if (IsEmulatorNotSupported(MODULE_USB_DDK)) {
        return;
    }
#ifndef ENABLE_EXTERNAL_DEVICE_DDK_SERVICE
    return;
#else
    std::lock_guard<std::mutex> lifecycleLock(g_lifecycleMutex);
    OHOS::sptr<OHOS::HDI::Usb::Ddk::V1_1::IUsbDdk> ddk = nullptr;
    OHOS::sptr<OHOS::IRemoteObject::DeathRecipient> recipient = nullptr;

    {
        std::unique_lock<std::shared_mutex> lock(g_mutex);
        if (g_ddk == nullptr) {
            EDM_LOGE(MODULE_USB_DDK, "ddk is null");
            return;
        }
        ddk = g_ddk;
        recipient = g_ddkRecipient;
    }
    {
        std::unordered_map<uint8_t*, int32_t> fdMap;
        std::unordered_map<uint8_t*, size_t> bufferSizeMap;
        std::unique_lock<std::shared_mutex> lock(g_fdMapMutex);
        fdMap.swap(g_fdMap);
        for (const auto& fdPair : fdMap) {
            if (fdPair.second != -1) {
                close(fdPair.second);
            }
        }
        bufferSizeMap.swap(g_bufferSizeMap);
        for (const auto& bufPair : bufferSizeMap) {
            munmap(bufPair.first, bufPair.second);
        }
    }

    int32_t ret = TransToUsbCode(ddk->Release());
    {
        std::unique_lock<std::shared_mutex> lock(g_mutex);
        g_ddkRecipient.clear();
        g_ddk.clear();
        if (ret == USB_DDK_SUCCESS) {
            g_initialized = false;
        }
    }
    UnregisterDeathRecipient(ddk, recipient);

#endif
}

int32_t OH_Usb_ReleaseResource()
{
    if (IsEmulatorNotSupported(MODULE_USB_DDK)) {
        return DDK_EMULATOR_NOT_SUPPORT;
    }
#ifdef ENABLE_EXTERNAL_DEVICE_DDK_SERVICE
    std::lock_guard<std::mutex> lifecycleLock(g_lifecycleMutex);
    OHOS::sptr<OHOS::HDI::Usb::Ddk::V1_1::IUsbDdk> ddk = nullptr;
    OHOS::sptr<OHOS::IRemoteObject::DeathRecipient> recipient = nullptr;

    {
        std::unique_lock<std::shared_mutex> lock(g_mutex);
        if (g_ddk == nullptr) {
            EDM_LOGE(MODULE_USB_DDK, "ddk is null");
            return USB_DDK_INVALID_OPERATION;
        }
        ddk = g_ddk;
        recipient = g_ddkRecipient;
    }
    {
        std::unordered_map<uint8_t*, int32_t> fdMap;
        std::unordered_map<uint8_t*, size_t> bufferSizeMap;
        std::unique_lock<std::shared_mutex> lock(g_fdMapMutex);
        fdMap.swap(g_fdMap);
        for (const auto& fdPair : fdMap) {
            if (fdPair.second != -1) {
                close(fdPair.second);
            }
        }
        bufferSizeMap.swap(g_bufferSizeMap);
        for (const auto& bufPair : bufferSizeMap) {
            munmap(bufPair.first, bufPair.second);
        }
    }

    int32_t ret = TransToUsbCode(ddk->Release());
    {
        std::unique_lock<std::shared_mutex> lock(g_mutex);
        if (ret != USB_DDK_SUCCESS) {
            EDM_LOGE(MODULE_USB_DDK, "release failed: %{public}d", ret);
        } else {
            g_initialized = false;
        }
        g_ddkRecipient.clear();
        g_ddk.clear();
    }
    UnregisterDeathRecipient(ddk, recipient);
    return ret;
#else
    return USB_DDK_INVALID_OPERATION;
#endif
}

int32_t OH_Usb_GetDeviceDescriptor(uint64_t deviceId, UsbDeviceDescriptor *desc)
{
    if (IsEmulatorNotSupported(MODULE_USB_DDK)) {
        return DDK_EMULATOR_NOT_SUPPORT;
    }
#ifdef ENABLE_EXTERNAL_DEVICE_DDK_SERVICE
    OHOS::sptr<OHOS::HDI::Usb::Ddk::V1_1::IUsbDdk> ddk = GetDdk();
    if (ddk == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "invalid obj");
        return USB_DDK_INVALID_OPERATION;
    }
    if (desc == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "param is null");
        return USB_DDK_INVALID_PARAMETER;
    }

    auto tmpDesc = reinterpret_cast<OHOS::HDI::Usb::Ddk::V1_1::UsbDeviceDescriptor *>(desc);
    int32_t ret = TransToUsbCode(ddk->GetDeviceDescriptor(deviceId, *tmpDesc));
    if (ret != USB_DDK_SUCCESS) {
        EDM_LOGE(MODULE_USB_DDK, "get device desc failed: %{public}d", ret);
        return ret;
    }
    return USB_DDK_SUCCESS;
#else
    return USB_DDK_INVALID_OPERATION;
#endif
}

int32_t OH_Usb_GetConfigDescriptor(
    uint64_t deviceId, uint8_t configIndex, struct UsbDdkConfigDescriptor ** const config)
{
    if (IsEmulatorNotSupported(MODULE_USB_DDK)) {
        return DDK_EMULATOR_NOT_SUPPORT;
    }
#ifdef ENABLE_EXTERNAL_DEVICE_DDK_SERVICE
    OHOS::sptr<OHOS::HDI::Usb::Ddk::V1_1::IUsbDdk> ddk = GetDdk();
    if (ddk == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "invalid obj");
        return USB_DDK_INVALID_OPERATION;
    }
    if (config == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "param is null");
        return USB_DDK_INVALID_PARAMETER;
    }
    std::vector<uint8_t> configDescriptor;
    int32_t ret = TransToUsbCode(ddk->GetConfigDescriptor(deviceId, configIndex, configDescriptor));
    if (ret != USB_DDK_SUCCESS) {
        EDM_LOGE(MODULE_USB_DDK, "get config desc failed");
        return ret;
    }

    return ParseUsbConfigDescriptor(configDescriptor, config);
#else
    return USB_DDK_INVALID_OPERATION;
#endif
}

void OH_Usb_FreeConfigDescriptor(UsbDdkConfigDescriptor * const config)
{
    if (IsEmulatorNotSupported(MODULE_USB_DDK)) {
        return;
    }
#ifndef ENABLE_EXTERNAL_DEVICE_DDK_SERVICE
    (void)config;
#else
    return FreeUsbConfigDescriptor(config);
#endif
}

int32_t OH_Usb_ClaimInterface(uint64_t deviceId, uint8_t interfaceIndex, uint64_t *interfaceHandle)
{
    if (IsEmulatorNotSupported(MODULE_USB_DDK)) {
        return DDK_EMULATOR_NOT_SUPPORT;
    }
#ifdef ENABLE_EXTERNAL_DEVICE_DDK_SERVICE
    OHOS::sptr<OHOS::HDI::Usb::Ddk::V1_1::IUsbDdk> ddk = GetDdk();
    if (ddk == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "invalid obj");
        return USB_DDK_INVALID_OPERATION;
    }
    if (interfaceHandle == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "param is null");
        return USB_DDK_INVALID_PARAMETER;
    }

    return TransToUsbCode(ddk->ClaimInterface(deviceId, interfaceIndex, *interfaceHandle));
#else
    return USB_DDK_INVALID_OPERATION;
#endif
}

int32_t OH_Usb_ReleaseInterface(uint64_t interfaceHandle)
{
    if (IsEmulatorNotSupported(MODULE_USB_DDK)) {
        return DDK_EMULATOR_NOT_SUPPORT;
    }
#ifdef ENABLE_EXTERNAL_DEVICE_DDK_SERVICE
    OHOS::sptr<OHOS::HDI::Usb::Ddk::V1_1::IUsbDdk> ddk = GetDdk();
    if (ddk == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "invalid obj");
        return USB_DDK_INVALID_OPERATION;
    }

    return TransToUsbCode(ddk->ReleaseInterface(interfaceHandle));
#else
    return USB_DDK_INVALID_OPERATION;
#endif
}

int32_t OH_Usb_SelectInterfaceSetting(uint64_t interfaceHandle, uint8_t settingIndex)
{
    if (IsEmulatorNotSupported(MODULE_USB_DDK)) {
        return DDK_EMULATOR_NOT_SUPPORT;
    }
#ifdef ENABLE_EXTERNAL_DEVICE_DDK_SERVICE
    OHOS::sptr<OHOS::HDI::Usb::Ddk::V1_1::IUsbDdk> ddk = GetDdk();
    if (ddk == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "invalid obj");
        return USB_DDK_INVALID_OPERATION;
    }

    return TransToUsbCode(ddk->SelectInterfaceSetting(interfaceHandle, settingIndex));
#else
    return USB_DDK_INVALID_OPERATION;
#endif
}

int32_t OH_Usb_GetCurrentInterfaceSetting(uint64_t interfaceHandle, uint8_t *settingIndex)
{
    if (IsEmulatorNotSupported(MODULE_USB_DDK)) {
        return DDK_EMULATOR_NOT_SUPPORT;
    }
#ifdef ENABLE_EXTERNAL_DEVICE_DDK_SERVICE
    OHOS::sptr<OHOS::HDI::Usb::Ddk::V1_1::IUsbDdk> ddk = GetDdk();
    if (ddk == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "invalid obj");
        return USB_DDK_INVALID_OPERATION;
    }

    if (settingIndex == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "param is null");
        return USB_DDK_INVALID_PARAMETER;
    }

    return TransToUsbCode(ddk->GetCurrentInterfaceSetting(interfaceHandle, *settingIndex));
#else
    return USB_DDK_INVALID_OPERATION;
#endif
}

int32_t OH_Usb_SendControlReadRequest(
    uint64_t interfaceHandle, const UsbControlRequestSetup *setup, uint32_t timeout, uint8_t *data, uint32_t *dataLen)
{
    if (IsEmulatorNotSupported(MODULE_USB_DDK)) {
        return DDK_EMULATOR_NOT_SUPPORT;
    }
#ifdef ENABLE_EXTERNAL_DEVICE_DDK_SERVICE
    OHOS::sptr<OHOS::HDI::Usb::Ddk::V1_1::IUsbDdk> ddk = GetDdk();
    if (ddk == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "invalid obj");
        return USB_DDK_INVALID_OPERATION;
    }

    if (setup == nullptr || data == nullptr || dataLen == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "param is null");
        return USB_DDK_INVALID_PARAMETER;
    }

    auto tmpSetUp = reinterpret_cast<const OHOS::HDI::Usb::Ddk::V1_1::UsbControlRequestSetup *>(setup);
    std::vector<uint8_t> dataTmp;
    int32_t ret = TransToUsbCode(ddk->SendControlReadRequest(interfaceHandle, *tmpSetUp, timeout, dataTmp));
    if (ret != 0) {
        EDM_LOGE(MODULE_USB_DDK, "send control req failed");
        return ret;
    }

    if (*dataLen < dataTmp.size()) {
        EDM_LOGE(MODULE_USB_DDK, "The data is too small");
        return USB_DDK_INVALID_PARAMETER;
    }

    if (memcpy_s(data, *dataLen, dataTmp.data(), dataTmp.size()) != 0) {
        EDM_LOGE(MODULE_USB_DDK, "copy data failed");
        return USB_DDK_MEMORY_ERROR;
    }
    *dataLen = dataTmp.size();
    return USB_DDK_SUCCESS;
#else
    return USB_DDK_INVALID_OPERATION;
#endif
}

int32_t OH_Usb_SendControlWriteRequest(uint64_t interfaceHandle, const UsbControlRequestSetup *setup, uint32_t timeout,
    const uint8_t *data, uint32_t dataLen)
{
    if (IsEmulatorNotSupported(MODULE_USB_DDK)) {
        return DDK_EMULATOR_NOT_SUPPORT;
    }
#ifdef ENABLE_EXTERNAL_DEVICE_DDK_SERVICE
    OHOS::sptr<OHOS::HDI::Usb::Ddk::V1_1::IUsbDdk> ddk = GetDdk();
    if (ddk == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "invalid obj");
        return USB_DDK_INVALID_OPERATION;
    }

    if (setup == nullptr || data == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "param is null");
        return USB_DDK_INVALID_PARAMETER;
    }

    auto tmpSetUp = reinterpret_cast<const OHOS::HDI::Usb::Ddk::V1_1::UsbControlRequestSetup *>(setup);
    std::vector<uint8_t> dataTmp(data, data + dataLen);
    return TransToUsbCode(ddk->SendControlWriteRequest(interfaceHandle, *tmpSetUp, timeout, dataTmp));
#else
    return USB_DDK_INVALID_OPERATION;
#endif
}

int32_t OH_Usb_SendPipeRequest(const UsbRequestPipe *pipe, UsbDeviceMemMap *devMmap)
{
    if (IsEmulatorNotSupported(MODULE_USB_DDK)) {
        return DDK_EMULATOR_NOT_SUPPORT;
    }
#ifdef ENABLE_EXTERNAL_DEVICE_DDK_SERVICE
    OHOS::sptr<OHOS::HDI::Usb::Ddk::V1_1::IUsbDdk> ddk = GetDdk();
    if (ddk == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "invalid obj");
        return USB_DDK_INVALID_OPERATION;
    }

    if (pipe == nullptr || devMmap == nullptr || devMmap->address == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "param is null");
        return USB_DDK_INVALID_PARAMETER;
    }

    if (devMmap->offset > devMmap->size || devMmap->bufferLength > devMmap->size - devMmap->offset) {
        EDM_LOGE(MODULE_USB_DDK,
            "invalid offset or bufferLength: size=%{public}zu, offset=%{public}u, len=%{public}u",
            devMmap->size, devMmap->offset, devMmap->bufferLength);
        return USB_DDK_INVALID_PARAMETER;
    }

    auto tmpSetUp = reinterpret_cast<const OHOS::HDI::Usb::Ddk::V1_1::UsbRequestPipe *>(pipe);
    return TransToUsbCode(ddk->SendPipeRequest(
        *tmpSetUp, devMmap->size, devMmap->offset, devMmap->bufferLength, devMmap->transferedLength));
#else
    return USB_DDK_INVALID_OPERATION;
#endif
}

int32_t OH_Usb_SendPipeRequestWithAshmem(const UsbRequestPipe *pipe, DDK_Ashmem *ashmem)
{
    if (IsEmulatorNotSupported(MODULE_USB_DDK)) {
        return DDK_EMULATOR_NOT_SUPPORT;
    }
#ifdef ENABLE_EXTERNAL_DEVICE_DDK_SERVICE
    OHOS::sptr<OHOS::HDI::Usb::Ddk::V1_1::IUsbDdk> ddk = GetDdk();
    if (ddk == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "invalid obj");
        return USB_DDK_INVALID_OPERATION;
    }

    if (pipe == nullptr || ashmem == nullptr || ashmem->address == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "param is null");
        return USB_DDK_INVALID_PARAMETER;
    }

    if (ashmem->offset > ashmem->size || ashmem->bufferLength > ashmem->size - ashmem->offset) {
        EDM_LOGE(MODULE_USB_DDK,
            "invalid offset or bufferLength: size=%{public}u, offset=%{public}u, len=%{public}u",
            ashmem->size, ashmem->offset, ashmem->bufferLength);
        return USB_DDK_INVALID_PARAMETER;
    }

    auto tmpSetUp = reinterpret_cast<const OHOS::HDI::Usb::Ddk::V1_1::UsbRequestPipe *>(pipe);
    std::vector<uint8_t> address = std::vector<uint8_t>(ashmem->address, ashmem->address + ashmem->size);
    OHOS::HDI::Usb::Ddk::V1_1::UsbAshmem usbAshmem = {
        ashmem->ashmemFd, address, ashmem->size, ashmem->offset, ashmem->bufferLength, 0};
    return TransToUsbCode(ddk->SendPipeRequestWithAshmem(*tmpSetUp, usbAshmem, ashmem->transferredLength));
#else
    return USB_DDK_INVALID_OPERATION;
#endif
}

int32_t OH_Usb_CreateDeviceMemMap(uint64_t deviceId, size_t size, UsbDeviceMemMap **devMmap)
{
    if (IsEmulatorNotSupported(MODULE_USB_DDK)) {
        return DDK_EMULATOR_NOT_SUPPORT;
    }
#ifdef ENABLE_EXTERNAL_DEVICE_DDK_SERVICE
    if (devMmap == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "invalid param");
        return USB_DDK_INVALID_PARAMETER;
    }
    OHOS::sptr<OHOS::HDI::Usb::Ddk::V1_1::IUsbDdk> ddk = GetDdk();
    if (ddk == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "%{public}s: invalid obj", __func__);
        return USB_DDK_INVALID_OPERATION;
    }

    int32_t fd = -1;
    int32_t ret = TransToUsbCode(ddk->GetDeviceMemMapFd(deviceId, fd));
    if (ret != USB_DDK_SUCCESS) {
        EDM_LOGE(MODULE_USB_DDK, "get fd failed, errno=%{public}d", errno);
        return ret;
    }
    if (ftruncate(fd, static_cast<off_t>(size)) != 0) {
        EDM_LOGE(MODULE_USB_DDK, "ftruncate failed, errno=%{public}d", errno);
        close(fd);
        return USB_DDK_MEMORY_ERROR;
    }

    auto buffer = static_cast<uint8_t *>(mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0));
    if (buffer == MAP_FAILED) {
        EDM_LOGE(MODULE_USB_DDK, "mmap failed, errno=%{public}d", errno);
        close(fd);
        return USB_DDK_MEMORY_ERROR;
    }

    UsbDeviceMemMap *memMap = new (std::nothrow) UsbDeviceMemMap({buffer, size, 0, size, 0});
    if (memMap == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "alloc dev mem failed, errno=%{public}d", errno);
        munmap(buffer, size);
        close(fd);
        return USB_DDK_MEMORY_ERROR;
    }

    std::unique_lock<std::shared_mutex> lock(g_fdMapMutex);
    if (g_fdMap.find(buffer) != g_fdMap.end() && g_fdMap[buffer] != -1) {
        EDM_LOGW(MODULE_USB_DDK, "fd exist, close old fd");
        close(g_fdMap[buffer]);
    }
    g_fdMap[buffer] = fd;

    *devMmap = memMap;
    return USB_DDK_SUCCESS;
#else
    return USB_DDK_INVALID_OPERATION;
#endif
}

void OH_Usb_DestroyDeviceMemMap(UsbDeviceMemMap *devMmap)
{
    if (IsEmulatorNotSupported(MODULE_USB_DDK)) {
        return;
    }
#ifndef ENABLE_EXTERNAL_DEVICE_DDK_SERVICE
    (void)devMmap;
#else
    std::unique_lock<std::shared_mutex> lock(g_fdMapMutex);
    if (devMmap == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "devMmap is nullptr");
        return;
    }

    uint8_t *buffer = devMmap->address;
    auto it = g_fdMap.find(buffer);
    if (it != g_fdMap.end()) {
        if (g_fdMap[buffer] != -1) {
            EDM_LOGD(MODULE_USB_DDK, "close fd");
            close(g_fdMap[buffer]);
        }
        g_fdMap.erase(it);
    }
    if (munmap(devMmap->address, devMmap->size) != 0) {
        EDM_LOGE(MODULE_USB_DDK, "munmap failed, retry allowed, address=%{private}zu, size="
            "%{public}zu, errno=%{public}d", reinterpret_cast<size_t>(devMmap->address), devMmap->size, errno);
        return;
    }
    delete devMmap;
    devMmap = nullptr;
#endif
}

int32_t OH_Usb_GetDevices(struct Usb_DeviceArray *devices)
{
    if (IsEmulatorNotSupported(MODULE_USB_DDK)) {
        return DDK_EMULATOR_NOT_SUPPORT;
    }
#ifdef ENABLE_EXTERNAL_DEVICE_DDK_SERVICE
    OHOS::sptr<OHOS::HDI::Usb::Ddk::V1_1::IUsbDdk> ddk = GetDdk();
    if (ddk == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "%{public}s: invalid obj", __func__);
        return USB_DDK_INVALID_OPERATION;
    }
    if (devices == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "%{public}s: param is null", __func__);
        return USB_DDK_INVALID_PARAMETER;
    }

    std::vector<uint64_t> deviceIds;
    int32_t ret = TransToUsbCode(ddk->GetDevices(deviceIds));
    if (ret != USB_DDK_SUCCESS) {
        EDM_LOGE(MODULE_USB_DDK, "%{public}s: get devices failed", __func__);
        return ret;
    }

    devices->num = deviceIds.size();
    for (size_t i = 0; i < deviceIds.size(); i++) {
        devices->deviceIds[i] = deviceIds[i];
    }

    return USB_DDK_SUCCESS;
#else
    return USB_DDK_INVALID_OPERATION;
#endif
}

int32_t OH_Usb_ControlTransfer(uint64_t deviceID, const struct UsbControlRequestSetup *setupPacket, uint8_t *data,
    uint32_t timeout)
{
    if (IsEmulatorNotSupported(MODULE_USB_DDK)) {
        return DDK_EMULATOR_NOT_SUPPORT;
    }
#ifdef ENABLE_EXTERNAL_DEVICE_DDK_SERVICE
    OHOS::sptr<OHOS::HDI::Usb::Ddk::V1_1::IUsbDdk> ddk = GetDdk();
    auto ddk_1_2 = OHOS::HDI::Usb::Ddk::V1_2::IUsbDdk::CastFrom(ddk);
    if (ddk == nullptr || ddk_1_2 == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "%{public}s: invalid obj", __func__);
        return USB_DDK_INVALID_OPERATION;
    }
    if (setupPacket == nullptr || data == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "%{public}s: param is null", __func__);
        return USB_DDK_INVALID_PARAMETER;
    }

    auto tmpSetUp = reinterpret_cast<const OHOS::HDI::Usb::Ddk::V1_1::UsbControlRequestSetup *>(setupPacket);
    std::vector<uint8_t> dataTmp(data, data + setupPacket->wLength);
    uint32_t transferredLength = 0;
    int32_t ret = TransToUsbCode(
        ddk_1_2->ControlTransfer(deviceID, *tmpSetUp, timeout, dataTmp, transferredLength), USB_DDK_IO_FAILED);
    if (ret != USB_DDK_SUCCESS) {
        EDM_LOGE(MODULE_USB_DDK, "%{public}s: control transfer failed", __func__);
        return ret;
    }

    if (dataTmp.size() > 0) {
        if (memcpy_s(data, setupPacket->wLength, dataTmp.data(), dataTmp.size()) != 0) {
            EDM_LOGE(MODULE_USB_DDK, "%{public}s: copy data failed", __func__);
            return USB_DDK_MEMORY_ERROR;
        }
    }
    return static_cast<int32_t>(transferredLength);
#else
    return USB_DDK_INVALID_OPERATION;
#endif
}

int32_t OH_Usb_GetNonRootHubs(struct Usb_NonRootHubArray *nonRootHub)
{
    if (IsEmulatorNotSupported(MODULE_USB_DDK)) {
        return DDK_EMULATOR_NOT_SUPPORT;
    }
#ifdef ENABLE_EXTERNAL_DEVICE_DDK_SERVICE
    OHOS::sptr<OHOS::HDI::Usb::Ddk::V1_1::IUsbDdk> ddk = GetDdk();
    auto ddk_1_2 = OHOS::HDI::Usb::Ddk::V1_2::IUsbDdk::CastFrom(ddk);
    if (ddk == nullptr || ddk_1_2 == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "%{public}s: invalid obj", __func__);
        return USB_DDK_INVALID_OPERATION;
    }
    if (nonRootHub == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "%{public}s: param is null", __func__);
        return USB_DDK_INVALID_PARAMETER;
    }

    std::vector<uint64_t> nonRootHubIds;
    int32_t ret = TransToUsbCode(ddk_1_2->GetNonRootHubs(nonRootHubIds));
    if (ret != USB_DDK_SUCCESS) {
        EDM_LOGE(MODULE_USB_DDK, "%{public}s: get non-root hubs failed", __func__);
        return ret;
    }

    nonRootHub->num = nonRootHubIds.size();
    for (size_t i = 0; i < nonRootHubIds.size(); i++) {
        nonRootHub->nonRootHubIds[i] = nonRootHubIds[i];
    }

    return USB_DDK_SUCCESS;
#else
    return USB_DDK_INVALID_OPERATION;
#endif
}

UsbDdkErrCode OH_Usb_CreateDeviceMemBuffer(uint64_t deviceId, uint32_t size, uint8_t **buffer)
{
    if (IsEmulatorNotSupported(MODULE_USB_DDK)) {
        return static_cast<UsbDdkErrCode>(DDK_EMULATOR_NOT_SUPPORT);
    }
#ifdef ENABLE_EXTERNAL_DEVICE_DDK_SERVICE
    if (buffer == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "%{public}s: param is null", __func__);
        return USB_DDK_INVALID_PARAMETER;
    }
    if (size == 0) {
        EDM_LOGE(MODULE_USB_DDK, "%{public}s: invalid size: %{public}u", __func__, size);
        return USB_DDK_INVALID_PARAMETER;
    }
    OHOS::sptr<OHOS::HDI::Usb::Ddk::V1_1::IUsbDdk> ddk = GetDdk();
    if (ddk == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "%{public}s: invalid obj", __func__);
        return USB_DDK_INVALID_OPERATION;
    }
 
    int32_t fd = -1;
    int32_t ret = TransToUsbCode(ddk->GetDeviceMemMapFd(deviceId, fd));
    if (ret != USB_DDK_SUCCESS) {
        EDM_LOGE(MODULE_USB_DDK, "%{public}s: get fd failed, errno=%{public}d", __func__, errno);
        return static_cast<UsbDdkErrCode>(ret);
    }
    if (ftruncate(fd, static_cast<off_t>(size)) != 0) {
        EDM_LOGE(MODULE_USB_DDK, "%{public}s: ftruncate failed, errno=%{public}d", __func__, errno);
        close(fd);
        return USB_DDK_MEMORY_ERROR;
    }

    auto bufferAddr = static_cast<uint8_t *>(mmap(nullptr, static_cast<size_t>(size),
        PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0));
    if (bufferAddr == MAP_FAILED) {
        EDM_LOGE(MODULE_USB_DDK, "%{public}s: mmap failed, errno=%{public}d", __func__, errno);
        close(fd);
        return USB_DDK_MEMORY_ERROR;
    }

    {
        std::unique_lock<std::shared_mutex> lock(g_fdMapMutex);
        if (g_fdMap.find(bufferAddr) != g_fdMap.end() && g_fdMap[bufferAddr] != -1) {
            EDM_LOGW(MODULE_USB_DDK, "%{public}s: fd exist, close old fd", __func__);
            close(g_fdMap[bufferAddr]);
        }
        g_fdMap[bufferAddr] = fd;
        g_bufferSizeMap[bufferAddr] = size;
    }
 
    *buffer = bufferAddr;
    return USB_DDK_SUCCESS;
#else
    return USB_DDK_INVALID_OPERATION;
#endif
}

UsbDdkErrCode OH_Usb_DestroyDeviceMemBuffer(uint8_t **buffer)
{
    if (IsEmulatorNotSupported(MODULE_USB_DDK)) {
        return static_cast<UsbDdkErrCode>(DDK_EMULATOR_NOT_SUPPORT);
    }
#ifdef ENABLE_EXTERNAL_DEVICE_DDK_SERVICE
    if (buffer == nullptr || *buffer == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "%{public}s: param is null", __func__);
        return USB_DDK_INVALID_PARAMETER;
    }
 
    uint8_t *bufferAddr = *buffer;
    std::unique_lock<std::shared_mutex> lock(g_fdMapMutex);
    auto sizeIt = g_bufferSizeMap.find(bufferAddr);
    if (sizeIt == g_bufferSizeMap.end()) {
        EDM_LOGE(MODULE_USB_DDK, "%{public}s: buffer not found in size map", __func__);
        return USB_DDK_INVALID_PARAMETER;
    }
    size_t size = sizeIt->second;

    auto fdIt = g_fdMap.find(bufferAddr);
    if (fdIt != g_fdMap.end()) {
        if (fdIt->second != -1) {
            close(fdIt->second);
        }
        g_fdMap.erase(fdIt);
    }

    if (munmap(bufferAddr, size) != 0) {
        EDM_LOGE(MODULE_USB_DDK, "%{public}s: munmap failed, errno=%{public}d", __func__, errno);
        g_bufferSizeMap.erase(sizeIt);
        return USB_DDK_MEMORY_ERROR;
    }

    g_bufferSizeMap.erase(sizeIt);
    *buffer = nullptr;
    return USB_DDK_SUCCESS;
#else
    (void)buffer;
    return USB_DDK_INVALID_OPERATION;
#endif
}

UsbDdkErrCode OH_Usb_WritePipe(const struct UsbRequestPipe *pipe, uint8_t *buffer, uint32_t bufferSize,
    uint32_t offset, uint32_t writeLength, uint32_t *transferredLength)
{
    if (IsEmulatorNotSupported(MODULE_USB_DDK)) {
        return static_cast<UsbDdkErrCode>(DDK_EMULATOR_NOT_SUPPORT);
    }
#ifdef ENABLE_EXTERNAL_DEVICE_DDK_SERVICE
    OHOS::sptr<OHOS::HDI::Usb::Ddk::V1_1::IUsbDdk> ddk = GetDdk();
    if (ddk == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "%{public}s: invalid obj", __func__);
        return USB_DDK_INVALID_OPERATION;
    }
    if (pipe == nullptr || buffer == nullptr || transferredLength == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "%{public}s: param is null", __func__);
        return USB_DDK_INVALID_PARAMETER;
    }

    size_t realSize = 0;
    {
        std::shared_lock<std::shared_mutex> lock(g_fdMapMutex);
        auto it = g_bufferSizeMap.find(const_cast<uint8_t *>(buffer));
        if (it == g_bufferSizeMap.end()) {
            EDM_LOGE(MODULE_USB_DDK, "%{public}s: buffer not from OH_Usb_CreateDeviceMemBuffer", __func__);
            return USB_DDK_INVALID_PARAMETER;
        }
        realSize = it->second;
    }

    if (realSize != static_cast<size_t>(bufferSize) || offset > realSize || writeLength > realSize - offset) {
        EDM_LOGE(MODULE_USB_DDK, "%{public}s: invalid param: realSize=%{public}zu, bufferSize=%{public}u,"
            " offset=%{public}u, len=%{public}u", __func__, realSize, bufferSize, offset, writeLength);
        return USB_DDK_INVALID_PARAMETER;
    }

    if ((pipe->endpoint & USB_DDK_ENDPOINT_DIR_MASK) == USB_DDK_DIR_IN) {
        EDM_LOGE(MODULE_USB_DDK, "%{public}s: endpoint is IN(read), cannot write: endpoint=%{public}u",
            __func__, pipe->endpoint);
        return USB_DDK_INVALID_PARAMETER;
    }

    auto tmpPipe = reinterpret_cast<const OHOS::HDI::Usb::Ddk::V1_1::UsbRequestPipe *>(pipe);
    return static_cast<UsbDdkErrCode>(TransToUsbCode(ddk->SendPipeRequest(
        *tmpPipe, static_cast<uint32_t>(realSize), offset, writeLength, *transferredLength)));
#else
    return USB_DDK_INVALID_OPERATION;
#endif
}

UsbDdkErrCode OH_Usb_ReadPipe(const struct UsbRequestPipe *pipe, uint8_t *buffer, uint32_t bufferSize,
    uint32_t offset, uint32_t readLength, uint32_t *transferredLength)
{
    if (IsEmulatorNotSupported(MODULE_USB_DDK)) {
        return static_cast<UsbDdkErrCode>(DDK_EMULATOR_NOT_SUPPORT);
    }
#ifdef ENABLE_EXTERNAL_DEVICE_DDK_SERVICE
    OHOS::sptr<OHOS::HDI::Usb::Ddk::V1_1::IUsbDdk> ddk = GetDdk();
    if (ddk == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "%{public}s: invalid obj", __func__);
        return USB_DDK_INVALID_OPERATION;
    }
    if (pipe == nullptr || buffer == nullptr || transferredLength == nullptr) {
        EDM_LOGE(MODULE_USB_DDK, "%{public}s: param is null", __func__);
        return USB_DDK_INVALID_PARAMETER;
    }

    size_t realSize = 0;
    {
        std::shared_lock<std::shared_mutex> lock(g_fdMapMutex);
        auto it = g_bufferSizeMap.find(buffer);
        if (it == g_bufferSizeMap.end()) {
            EDM_LOGE(MODULE_USB_DDK, "%{public}s: buffer not from OH_Usb_CreateDeviceMemBuffer", __func__);
            return USB_DDK_INVALID_PARAMETER;
        }
        realSize = it->second;
    }

    if (realSize != static_cast<size_t>(bufferSize) || offset > realSize || readLength > realSize - offset) {
        EDM_LOGE(MODULE_USB_DDK, "%{public}s: invalid param: realSize=%{public}zu, bufferSize=%{public}u,"
            " offset=%{public}u, len=%{public}u", __func__, realSize, bufferSize, offset, readLength);
        return USB_DDK_INVALID_PARAMETER;
    }

    if ((pipe->endpoint & USB_DDK_ENDPOINT_DIR_MASK) != USB_DDK_DIR_IN) {
        EDM_LOGE(MODULE_USB_DDK, "%{public}s: endpoint is OUT(write), cannot read: endpoint=%{public}u",
            __func__, pipe->endpoint);
        return USB_DDK_INVALID_PARAMETER;
    }

    auto tmpPipe = reinterpret_cast<const OHOS::HDI::Usb::Ddk::V1_1::UsbRequestPipe *>(pipe);
    return static_cast<UsbDdkErrCode>(TransToUsbCode(ddk->SendPipeRequest(
        *tmpPipe, static_cast<uint32_t>(realSize), offset, readLength, *transferredLength)));
#else
    return USB_DDK_INVALID_OPERATION;
#endif
}