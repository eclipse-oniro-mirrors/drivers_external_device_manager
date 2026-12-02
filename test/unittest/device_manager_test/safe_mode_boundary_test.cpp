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

#include <unordered_set>
#include <gtest/gtest.h>
#include "edm_errors.h"
#define private public
#include "dev_change_callback.h"
#include "etx_device_mgr.h"
#undef private
#include "driver_pkg_manager.h"
#include "driver_report_sys_event.h"
#include "safe_mode_checker.h"

namespace OHOS {
namespace ExternalDeviceManager {
using namespace testing::ext;

class SafeModeBoundaryTest : public testing::Test {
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
 * Function: DevChangeCallback::OnDeviceAdd
 * Case: a device without a matched driver does not produce a block event in safe mode
 */
HWTEST_F(SafeModeBoundaryTest, NoEventWithoutMatchedDriver, TestSize.Level1)
{
    DriverPkgManager::GetInstance().Init();
    int32_t reportCount = 0;
    ExtDevReportSysEvent::SetSafeModeWriterForTest([&reportCount](const SafeModeBlockInfo &info) {
        reportCount++;
        return static_cast<int32_t>(EDM_OK);
    });
    SafeModeChecker::SetBootModeValueForTest(SafeModeChecker::SAFE_MODE_PARAM_VALUE);
    auto callback = std::make_shared<DevChangeCallback>();
    auto device = std::make_shared<DeviceInfo>(11, BusType::BUS_TYPE_TEST, "safeModeBoundaryInfo");
    device->devInfo_.deviceId = 11;

    int32_t ret = callback->OnDeviceAdd(device);
    EXPECT_EQ(ret, EDM_OK);
    EXPECT_EQ(reportCount, 0);
    ret = callback->OnDeviceRemove(device);
    EXPECT_EQ(ret, EDM_OK);
}

/*
 * Feature: safe mode launch interception
 * Function: DevChangeCallback::OnDeviceAdd
 * Case: normal mode device add does not produce a block event
 */
HWTEST_F(SafeModeBoundaryTest, NoEventInNormalMode, TestSize.Level1)
{
    DriverPkgManager::GetInstance().Init();
    int32_t reportCount = 0;
    ExtDevReportSysEvent::SetSafeModeWriterForTest([&reportCount](const SafeModeBlockInfo &info) {
        reportCount++;
        return static_cast<int32_t>(EDM_OK);
    });
    SafeModeChecker::SetBootModeValueForTest("charger");
    auto callback = std::make_shared<DevChangeCallback>();
    auto device = std::make_shared<DeviceInfo>(12, BusType::BUS_TYPE_TEST, "normalModeBoundaryInfo");
    device->devInfo_.deviceId = 12;

    int32_t ret = callback->OnDeviceAdd(device);
    EXPECT_EQ(ret, EDM_OK);
    EXPECT_EQ(reportCount, 0);
    ret = callback->OnDeviceRemove(device);
    EXPECT_EQ(ret, EDM_OK);
}

/*
 * Feature: safe mode launch interception
 * Function: ExtDeviceManager::MatchDriverInfos
 * Case: driver package rematch without a matched driver does not produce a block event
 */
HWTEST_F(SafeModeBoundaryTest, NoEventWhenRematchHasNoDriver, TestSize.Level1)
{
    DriverPkgManager::GetInstance().Init();
    ExtDeviceManager &extMgr = ExtDeviceManager::GetInstance();
    auto device = std::make_shared<DeviceInfo>(13, BusType::BUS_TYPE_TEST, "safeModeRematchInfo");
    device->devInfo_.deviceId = 13;
    auto callback = std::make_shared<DevChangeCallback>();
    int32_t ret = callback->OnDeviceAdd(device);
    EXPECT_EQ(ret, EDM_OK);

    int32_t reportCount = 0;
    ExtDevReportSysEvent::SetSafeModeWriterForTest([&reportCount](const SafeModeBlockInfo &info) {
        reportCount++;
        return static_cast<int32_t>(EDM_OK);
    });
    SafeModeChecker::SetBootModeValueForTest(SafeModeChecker::SAFE_MODE_PARAM_VALUE);
    std::unordered_set<uint64_t> deviceIds = {13};
    extMgr.MatchDriverInfos(deviceIds);
    EXPECT_EQ(reportCount, 0);

    ret = callback->OnDeviceRemove(device);
    EXPECT_EQ(ret, EDM_OK);
}
} // namespace ExternalDeviceManager
} // namespace OHOS
