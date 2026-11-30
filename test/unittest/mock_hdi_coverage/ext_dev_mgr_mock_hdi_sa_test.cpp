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

#include <gtest/gtest.h>

#include "accesstoken_kit.h"
#include "nativetoken_kit.h"
#include "token_setproc.h"

#include "edm_errors.h"
#include "hilog_wrapper.h"
#include "driver_ext_mgr_client.h"
#include "mock_hdi_env.h"
#include "mock_hdi_test_helper.h"

namespace OHOS {
namespace ExternalDeviceManager {
using namespace testing::ext;

namespace {
enum class SaTestEnv {
    ENV_UNKNOWN,
    ENV_MOCK_SA,   // mock SA registered in this process
    ENV_REAL_SA,   // real SA 5110 already running (real device / board)
    ENV_NO_SAMGR,  // samgr unavailable, cannot register mock
};

SaTestEnv g_env = SaTestEnv::ENV_UNKNOWN;
sptr<IRemoteObject> g_mockService = nullptr;

void GetNativeToken()
{
    uint64_t tokenId;
    const char **perms = new const char *[2];
    perms[0] = "ohos.permission.ACCESS_EXTENSIONAL_DEVICE_DRIVER";
    perms[1] = "ohos.permission.ACCESS_DDK_DRIVERS";

    NativeTokenInfoParams infoInstance = {
        .dcapsNum = 0,
        .permsNum = 2,
        .aclsNum = 0,
        .dcaps = nullptr,
        .perms = perms,
        .acls = nullptr,
        .aplStr = "system_core",
    };

    infoInstance.processName = "MockSaTestCase";
    tokenId = GetAccessTokenId(&infoInstance);
    EXPECT_EQ(0, SetSelfTokenID(tokenId));
    OHOS::Security::AccessToken::AccessTokenKit::ReloadNativeTokenInfo();
    delete[] perms;
}
} // namespace

class DriverExtMgrClientMockTest : public testing::Test {
public:
    static void SetUpTestSuite()
    {
        GetNativeToken();
        g_env = SaTestEnv::ENV_NO_SAMGR;
        if (MockHdiEnv::HasRealSaEnvironment()) {
            // real SA is running (real device / board): keep it untouched and
            // default to success per the requirement
            g_env = SaTestEnv::ENV_REAL_SA;
            GTEST_LOG_(INFO) << "real SA 5110 is running, mock cases default to success";
            return;
        }
        sptr<MockDriverExtMgrService> service = sptr<MockDriverExtMgrService>::MakeSptr();
        int32_t ret = MockHdiEnv::TryRegisterMockSa(service);
        if (ret == EDM_OK) {
            g_mockService = service;
            g_env = SaTestEnv::ENV_MOCK_SA;
            GTEST_LOG_(INFO) << "mock SA 5110 registered in process";
        } else {
            GTEST_LOG_(INFO) << "register mock SA failed, ret=" << ret;
        }
    }

    static void TearDownTestSuite()
    {
        if (g_env != SaTestEnv::ENV_MOCK_SA) {
            return;
        }
        MockHdiEnv::UnregisterMockSa();
        g_mockService = nullptr;
        g_env = SaTestEnv::ENV_UNKNOWN;
    }

    void SetUp() override
    {
        // default to success (skip) when the environment has no mock SA
        if (g_env != SaTestEnv::ENV_MOCK_SA) {
            GTEST_SKIP() << "skip: no mock SA env (real SA running or samgr unavailable)";
        }
    }
};

HWTEST_F(DriverExtMgrClientMockTest, QueryDevice001, TestSize.Level1)
{
    std::vector<std::shared_ptr<DeviceData>> devices;
    UsbErrCode ret = DriverExtMgrClient::GetInstance().QueryDevice(static_cast<uint32_t>(BusType::BUS_TYPE_USB),
        devices);
    EXPECT_EQ(ret, UsbErrCode::EDM_OK);
    ASSERT_EQ(devices.size(), static_cast<size_t>(1));
    EXPECT_EQ(devices[0]->deviceId, MOCK_USB_DEVICE_ID);
    EXPECT_EQ(devices[0]->busType, BusType::BUS_TYPE_USB);
    EXPECT_FALSE(devices[0]->descripton.empty());
}

HWTEST_F(DriverExtMgrClientMockTest, QueryDeviceInvalidBusType002, TestSize.Level1)
{
    std::vector<std::shared_ptr<DeviceData>> devices;
    UsbErrCode ret = DriverExtMgrClient::GetInstance().QueryDevice(0, devices);
    EXPECT_EQ(ret, UsbErrCode::EDM_ERR_INVALID_PARAM);
    EXPECT_TRUE(devices.empty());
}

HWTEST_F(DriverExtMgrClientMockTest, BindDevice001, TestSize.Level1)
{
    auto callback = sptr<MockConnectCallback>::MakeSptr();
    ASSERT_NE(callback, nullptr);
    UsbErrCode ret = DriverExtMgrClient::GetInstance().BindDevice(MOCK_USB_DEVICE_ID, callback);
    EXPECT_EQ(ret, UsbErrCode::EDM_OK);
    EXPECT_EQ(callback->onConnectCount, 1);
    EXPECT_EQ(callback->lastConnectDeviceId, MOCK_USB_DEVICE_ID);
    EXPECT_EQ(callback->lastConnectErrCode, UsbErrCode::EDM_OK);
}

HWTEST_F(DriverExtMgrClientMockTest, BindDeviceNullCallback002, TestSize.Level1)
{
    sptr<IDriverExtMgrCallback> callback = nullptr;
    UsbErrCode ret = DriverExtMgrClient::GetInstance().BindDevice(MOCK_USB_DEVICE_ID, callback);
    EXPECT_EQ(ret, UsbErrCode::EDM_ERR_INVALID_PARAM);
}

HWTEST_F(DriverExtMgrClientMockTest, UnBindDevice001, TestSize.Level1)
{
    UsbErrCode ret = DriverExtMgrClient::GetInstance().UnBindDevice(MOCK_BOUND_DEVICE_ID);
    EXPECT_EQ(ret, UsbErrCode::EDM_OK);
}

HWTEST_F(DriverExtMgrClientMockTest, UnBindDeviceUnknown002, TestSize.Level1)
{
    UsbErrCode ret = DriverExtMgrClient::GetInstance().UnBindDevice(0);
    EXPECT_EQ(ret, UsbErrCode::EDM_NOK);
}

HWTEST_F(DriverExtMgrClientMockTest, BindDriverWithDeviceId001, TestSize.Level1)
{
    auto callback = sptr<MockConnectCallback>::MakeSptr();
    ASSERT_NE(callback, nullptr);
    UsbErrCode ret = DriverExtMgrClient::GetInstance().BindDriverWithDeviceId(MOCK_BOUND_DEVICE_ID, callback);
    EXPECT_EQ(ret, UsbErrCode::EDM_OK);
    EXPECT_EQ(callback->onConnectCount, 1);
    EXPECT_EQ(callback->lastConnectDeviceId, MOCK_BOUND_DEVICE_ID);
}

HWTEST_F(DriverExtMgrClientMockTest, UnbindDriverWithDeviceId001, TestSize.Level1)
{
    UsbErrCode ret = DriverExtMgrClient::GetInstance().UnbindDriverWithDeviceId(MOCK_BOUND_DEVICE_ID);
    EXPECT_EQ(ret, UsbErrCode::EDM_OK);
}

HWTEST_F(DriverExtMgrClientMockTest, QueryDeviceInfo001, TestSize.Level1)
{
    std::vector<std::shared_ptr<DeviceInfoData>> deviceInfos;
    UsbErrCode ret = DriverExtMgrClient::GetInstance().QueryDeviceInfo(MOCK_USB_DEVICE_ID, deviceInfos);
    EXPECT_EQ(ret, UsbErrCode::EDM_OK);
    ASSERT_EQ(deviceInfos.size(), static_cast<size_t>(1));
    EXPECT_EQ(deviceInfos[0]->deviceId, MOCK_USB_DEVICE_ID);
    EXPECT_TRUE(deviceInfos[0]->isDriverMatched);
    EXPECT_EQ(deviceInfos[0]->driverUid, MOCK_DRIVER_UID);
}

HWTEST_F(DriverExtMgrClientMockTest, QueryDriverInfo001, TestSize.Level1)
{
    std::vector<std::shared_ptr<DriverInfoData>> driverInfos;
    UsbErrCode ret = DriverExtMgrClient::GetInstance().QueryDriverInfo(MOCK_DRIVER_UID, driverInfos);
    EXPECT_EQ(ret, UsbErrCode::EDM_OK);
    ASSERT_EQ(driverInfos.size(), static_cast<size_t>(1));
    EXPECT_EQ(driverInfos[0]->driverUid, MOCK_DRIVER_UID);
    EXPECT_EQ(driverInfos[0]->driverName, MOCK_DRIVER_NAME);
    EXPECT_EQ(driverInfos[0]->busType, BusType::BUS_TYPE_USB);
}

HWTEST_F(DriverExtMgrClientMockTest, QueryDriverInfoNotFound002, TestSize.Level1)
{
    std::vector<std::shared_ptr<DriverInfoData>> driverInfos;
    UsbErrCode ret = DriverExtMgrClient::GetInstance().QueryDriverInfo("noSuchDriver", driverInfos);
    EXPECT_EQ(ret, UsbErrCode::EDM_NOK);
    EXPECT_TRUE(driverInfos.empty());
}

HWTEST_F(DriverExtMgrClientMockTest, NotifyUsbPeripheralFault001, TestSize.Level1)
{
    UsbErrCode ret = DriverExtMgrClient::GetInstance().NotifyUsbPeripheralFault("USB", "USB_FAULT");
    EXPECT_EQ(ret, UsbErrCode::EDM_OK);
}

HWTEST_F(DriverExtMgrClientMockTest, NotifyUsbPeripheralFaultInvalid002, TestSize.Level1)
{
    UsbErrCode ret = DriverExtMgrClient::GetInstance().NotifyUsbPeripheralFault("", "");
    EXPECT_EQ(ret, UsbErrCode::EDM_ERR_INVALID_PARAM);
}
} // namespace ExternalDeviceManager
} // namespace OHOS
