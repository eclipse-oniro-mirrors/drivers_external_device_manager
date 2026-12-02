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
#include "edm_errors.h"
#define private public
#include "device.h"
#undef private
#include "driver_report_sys_event.h"
#include "safe_mode_checker.h"
#include "usb_device_info.h"

namespace OHOS {
namespace ExternalDeviceManager {
using namespace testing::ext;

class SafeModeDeviceConnectTest : public testing::Test {
public:
    void SetUp() override
    {
        SafeModeChecker::ClearBootModeValueForTest();
        ExtDevReportSysEvent::SetSafeModeWriterForTest(nullptr);
    }
    void TearDown() override
    {
        SafeModeChecker::ClearBootModeValueForTest();
        ExtDevReportSysEvent::SetSafeModeWriterForTest(nullptr);
    }
};

/*
 * Feature: safe mode launch interception
 * Function: Device::Connect
 * Case: automatic connect returns before creating the notify object in safe mode
 */
HWTEST_F(SafeModeDeviceConnectTest, ConnectShortCircuitsInSafeMode, TestSize.Level1)
{
    auto usbDeviceInfo = std::make_shared<UsbDeviceInfo>(1, "testInfo");
    auto device = std::make_shared<Device>(usbDeviceInfo);
    device->AddBundleInfo("com.test.bundle" + Device::GetStiching() + "TestAbility", nullptr);
    SafeModeBlockInfo captured;
    int32_t reportCount = 0;
    ExtDevReportSysEvent::SetSafeModeWriterForTest([&captured, &reportCount](const SafeModeBlockInfo &info) {
        captured = info;
        reportCount++;
        return static_cast<int32_t>(EDM_OK);
    });
    SafeModeChecker::SetBootModeValueForTest(SafeModeChecker::SAFE_MODE_PARAM_VALUE);

    int32_t ret = device->Connect();
    EXPECT_EQ(ret, EDM_ERR_SERVICE_NOT_BOUND);
    EXPECT_EQ(device->connectNofitier_, nullptr);
    EXPECT_EQ(reportCount, 1);
    EXPECT_EQ(captured.bundleName, "com.test.bundle");
    EXPECT_EQ(captured.abilityName, "TestAbility");
}

/*
 * Feature: safe mode launch interception
 * Function: Device::Connect
 * Case: normal mode still enters the connect path
 */
HWTEST_F(SafeModeDeviceConnectTest, NonSafeModeEntersConnectPath, TestSize.Level1)
{
    auto usbDeviceInfo = std::make_shared<UsbDeviceInfo>(2, "testInfo2");
    auto device = std::make_shared<Device>(usbDeviceInfo);
    device->AddBundleInfo("com.test.bundle" + Device::GetStiching() + "TestAbility", nullptr);
    int32_t reportCount = 0;
    ExtDevReportSysEvent::SetSafeModeWriterForTest([&reportCount](const SafeModeBlockInfo &info) {
        reportCount++;
        return static_cast<int32_t>(EDM_OK);
    });
    SafeModeChecker::SetBootModeValueForTest("charger");

    int32_t ret = device->Connect();
    EXPECT_NE(ret, EDM_ERR_SERVICE_NOT_BOUND);
    EXPECT_NE(device->connectNofitier_, nullptr);
    EXPECT_EQ(reportCount, 0);
}
} // namespace ExternalDeviceManager
} // namespace OHOS
