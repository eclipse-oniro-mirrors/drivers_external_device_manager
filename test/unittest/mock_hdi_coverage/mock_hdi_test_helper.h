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

#ifndef EXT_DEV_MGR_MOCK_HDI_TEST_HELPER_H
#define EXT_DEV_MGR_MOCK_HDI_TEST_HELPER_H

#include <string>

#include "edm_errors.h"
#include "driver_ext_mgr_stub.h"
#include "driver_ext_mgr_callback_stub.h"
#include "driver_ext_mgr_types.h"
#include "ibus_extension.h"
#include "idev_change_callback.h"
#include "idriver_change_callback.h"
#include "usb_driver_info.h"

namespace OHOS {
namespace ExternalDeviceManager {

constexpr uint16_t MOCK_DEVICE_VID = 0x2207; // the mock HDI descriptor VID
constexpr uint16_t MOCK_DEVICE_PID = 0x0018; // the mock HDI descriptor PID
constexpr uint64_t MOCK_USB_DEVICE_ID = (6ULL << 32) | 2;   // busNum 6, devAddr 2
constexpr uint64_t MOCK_BOUND_DEVICE_ID = (6ULL << 32) | 3; // busNum 6, devAddr 3
inline const std::string MOCK_DRIVER_UID = "mockDriverUid";
inline const std::string MOCK_DRIVER_NAME = "mockDriverName";

/**
 * @brief escape the inner quotes of a JSON string value
 */
inline std::string EscapeJsonQuotes(const std::string &text)
{
    std::string escaped;
    for (char ch : text) {
        if (ch == '"') {
            escaped += "\\\"";
        } else {
            escaped += ch;
        }
    }
    return escaped;
}

/**
 * @brief build driver metadata JSON; ext_info embeds the UsbDriverInfo JSON
 */
inline std::string BuildDriverJson(const std::string &busName, const std::string &vids,
    const std::string &pids, bool launchOnBind = false)
{
    std::string extInfo = "{\"pids\":[" + pids + "],\"vids\":[" + vids + "]}";
    return "{\"bus\":\"" + busName + "\",\"vendor\":\"mockVendor\",\"version\":\"1.0.0\","
        "\"description\":\"\",\"ext_info\":\"" + EscapeJsonQuotes(extInfo) + "\",\"launch_on_bind\":" +
        (launchOnBind ? "true" : "false") + "}";
}

inline std::shared_ptr<DriverInfo> BuildDriverInfo(const std::string &busName, const std::string &vids,
    const std::string &pids, bool launchOnBind = false)
{
    auto drvInfo = std::make_shared<DriverInfo>("mockBundle", "mockDriver");
    if (drvInfo->UnSerialize(BuildDriverJson(busName, vids, pids, launchOnBind)) != EDM_OK) {
        return nullptr;
    }
    return drvInfo;
}

class FakeUsbBusExtension : public IBusExtension {
public:
    std::shared_ptr<DriverInfoExt> ParseDriverInfo(const std::map<std::string, std::string> &metadata) override
    {
        return std::make_shared<UsbDriverInfo>();
    }

    std::shared_ptr<DriverInfoExt> GetNewDriverInfoExtObject() override
    {
        return std::make_shared<UsbDriverInfo>();
    }

    bool MatchDriver(const DriverInfo &driver, const DeviceInfo &device, const std::string &type) override
    {
        return false;
    }

    int32_t SetDevChangeCallback(std::shared_ptr<IDevChangeCallback> callback) override
    {
        return EDM_OK;
    }

    BusType GetBusType() override
    {
        return BusType::BUS_TYPE_USB;
    }

    std::shared_ptr<IDriverChangeCallback> AcquireDriverChangeCallback() override
    {
        return nullptr;
    }
};

class CaptureDevChangeCallback : public IDevChangeCallback {
public:
    int32_t OnDeviceAdd(std::shared_ptr<DeviceInfo> device) override
    {
        device_ = device;
        return EDM_OK;
    }

    int32_t OnDeviceRemove(std::shared_ptr<DeviceInfo> device) override
    {
        device_ = nullptr;
        return EDM_OK;
    }

    std::shared_ptr<DeviceInfo> device_ = nullptr;
};

class MockDriverExtMgrService : public DriverExtMgrStub {
public:
    ErrCode QueryDevice(
        int32_t &errorCode, uint32_t busType, std::vector<std::shared_ptr<DeviceData>> &devices) override
    {
        if (busType == 0) {
            errorCode = static_cast<int32_t>(UsbErrCode::EDM_ERR_INVALID_PARAM);
            return static_cast<int32_t>(UsbErrCode::EDM_OK);
        }
        auto dev = std::make_shared<USBDevice>();
        dev->busType = BusType::BUS_TYPE_USB;
        dev->deviceId = MOCK_USB_DEVICE_ID;
        dev->descripton = "mock usb device";
        dev->vendorId = MOCK_DEVICE_VID;
        dev->productId = MOCK_DEVICE_PID;
        devices.push_back(dev);
        errorCode = static_cast<int32_t>(UsbErrCode::EDM_OK);
        return static_cast<int32_t>(UsbErrCode::EDM_OK);
    }

    ErrCode BindDevice(
        int32_t &errorCode, uint64_t deviceId, const sptr<IDriverExtMgrCallback> &connectCallback) override
    {
        if (connectCallback == nullptr) {
            errorCode = static_cast<int32_t>(UsbErrCode::EDM_ERR_INVALID_PARAM);
            return static_cast<int32_t>(UsbErrCode::EDM_OK);
        }
        sptr<IRemoteObject> nullObj = nullptr;
        connectCallback->OnConnect(deviceId, nullObj, ErrMsg(UsbErrCode::EDM_OK, "mock bind success"));
        errorCode = static_cast<int32_t>(UsbErrCode::EDM_OK);
        return static_cast<int32_t>(UsbErrCode::EDM_OK);
    }

    ErrCode UnBindDevice(int32_t &errorCode, uint64_t deviceId) override
    {
        errorCode = (deviceId == MOCK_BOUND_DEVICE_ID) ? static_cast<int32_t>(UsbErrCode::EDM_OK)
                                                        : static_cast<int32_t>(UsbErrCode::EDM_NOK);
        return static_cast<int32_t>(UsbErrCode::EDM_OK);
    }

    ErrCode BindDriverWithDeviceId(
        int32_t &errorCode, uint64_t deviceId, const sptr<IDriverExtMgrCallback> &connectCallback) override
    {
        if (connectCallback == nullptr) {
            errorCode = static_cast<int32_t>(UsbErrCode::EDM_ERR_INVALID_PARAM);
            return static_cast<int32_t>(UsbErrCode::EDM_OK);
        }
        sptr<IRemoteObject> nullObj = nullptr;
        connectCallback->OnConnect(deviceId, nullObj, ErrMsg(UsbErrCode::EDM_OK, "mock bind driver success"));
        errorCode = static_cast<int32_t>(UsbErrCode::EDM_OK);
        return static_cast<int32_t>(UsbErrCode::EDM_OK);
    }

    ErrCode UnBindDriverWithDeviceId(int32_t &errorCode, uint64_t deviceId) override
    {
        errorCode = (deviceId == MOCK_BOUND_DEVICE_ID) ? static_cast<int32_t>(UsbErrCode::EDM_OK)
                                                        : static_cast<int32_t>(UsbErrCode::EDM_NOK);
        return static_cast<int32_t>(UsbErrCode::EDM_OK);
    }

    ErrCode QueryDeviceInfo(int32_t &errorCode, std::vector<std::shared_ptr<DeviceInfoData>> &deviceInfos,
        bool isByDeviceId = false, const uint64_t deviceId = 0) override
    {
        if (isByDeviceId && deviceId != MOCK_USB_DEVICE_ID) {
            errorCode = static_cast<int32_t>(UsbErrCode::EDM_NOK);
            return static_cast<int32_t>(UsbErrCode::EDM_OK);
        }
        auto info = std::make_shared<DeviceInfoData>();
        info->deviceId = MOCK_USB_DEVICE_ID;
        info->isDriverMatched = true;
        info->driverUid = MOCK_DRIVER_UID;
        deviceInfos.push_back(info);
        errorCode = static_cast<int32_t>(UsbErrCode::EDM_OK);
        return static_cast<int32_t>(UsbErrCode::EDM_OK);
    }

    ErrCode QueryDriverInfo(int32_t &errorCode, std::vector<std::shared_ptr<DriverInfoData>> &driverInfos,
        bool isByDriverUid = false, const std::string &driverUid = "") override
    {
        if (isByDriverUid && driverUid != MOCK_DRIVER_UID) {
            errorCode = static_cast<int32_t>(UsbErrCode::EDM_NOK);
            return static_cast<int32_t>(UsbErrCode::EDM_OK);
        }
        auto info = std::make_shared<DriverInfoData>();
        info->busType = BusType::BUS_TYPE_USB;
        info->driverUid = MOCK_DRIVER_UID;
        info->driverName = MOCK_DRIVER_NAME;
        info->bundleSize = "1.0MB";
        info->version = "1.0.0";
        info->description = "mock driver package";
        driverInfos.push_back(info);
        errorCode = static_cast<int32_t>(UsbErrCode::EDM_OK);
        return static_cast<int32_t>(UsbErrCode::EDM_OK);
    }

    ErrCode NotifyUsbPeripheralFault(const std::string &domain, const std::string &faultName) override
    {
        if (domain.empty() || faultName.empty()) {
            return static_cast<int32_t>(UsbErrCode::EDM_ERR_INVALID_PARAM);
        }
        return static_cast<int32_t>(UsbErrCode::EDM_OK);
    }
};

class MockConnectCallback : public DriverExtMgrCallbackStub {
public:
    ErrCode OnConnect(uint64_t deviceId, const sptr<IRemoteObject> &drvExtObj, const ErrMsg &errMsg) override
    {
        (void)drvExtObj;
        onConnectCount++;
        lastConnectDeviceId = deviceId;
        lastConnectErrCode = errMsg.errCode;
        return EDM_OK;
    }

    ErrCode OnDisconnect(uint64_t deviceId, const ErrMsg &errMsg) override
    {
        (void)errMsg;
        onDisconnectCount++;
        lastDisconnectDeviceId = deviceId;
        return EDM_OK;
    }

    ErrCode OnUnBind(uint64_t deviceId, const ErrMsg &errMsg) override
    {
        (void)errMsg;
        onUnbindCount++;
        lastUnbindDeviceId = deviceId;
        return EDM_OK;
    }

    int onConnectCount = 0;
    int onDisconnectCount = 0;
    int onUnbindCount = 0;
    uint64_t lastConnectDeviceId = 0;
    uint64_t lastDisconnectDeviceId = 0;
    uint64_t lastUnbindDeviceId = 0;
    UsbErrCode lastConnectErrCode = UsbErrCode::EDM_NOK;
};

} // namespace ExternalDeviceManager
} // namespace OHOS

#endif // EXT_DEV_MGR_MOCK_HDI_TEST_HELPER_H
