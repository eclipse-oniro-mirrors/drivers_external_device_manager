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
#include "driver_extension_controller.h"
#include "driver_report_sys_event.h"
#include "safe_mode_checker.h"

namespace OHOS {
namespace ExternalDeviceManager {
using namespace testing::ext;

namespace {
class TestConnectCallback : public IDriverExtensionConnectCallback {
public:
    int32_t OnConnectDone(const sptr<IRemoteObject> &remote, int resultCode) override
    {
        return static_cast<int32_t>(EDM_OK);
    }
    int32_t OnDisconnectDone(int resultCode) override
    {
        return static_cast<int32_t>(EDM_OK);
    }
    bool HasConnectionInfo() const
    {
        return info_ != nullptr;
    }
};
} // namespace

class SafeModeInterceptTest : public testing::Test {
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
 * Function: DriverExtensionController::StartDriverExtension
 * Case: start is blocked in safe mode
 */
HWTEST_F(SafeModeInterceptTest, StartBlockedInSafeMode, TestSize.Level1)
{
    int32_t reportCount = 0;
    ExtDevReportSysEvent::SetSafeModeWriterForTest([&reportCount](const SafeModeBlockInfo &info) {
        reportCount++;
        return static_cast<int32_t>(EDM_OK);
    });
    SafeModeChecker::SetBootModeValueForTest(SafeModeChecker::SAFE_MODE_PARAM_VALUE);
    int32_t ret = DriverExtensionController::GetInstance().StartDriverExtension("com.test.bundle", "TestAbility");
    EXPECT_EQ(ret, EDM_ERR_SERVICE_NOT_BOUND);
    EXPECT_EQ(reportCount, 1);
}

/*
 * Feature: safe mode launch interception
 * Function: DriverExtensionController::ConnectDriverExtension
 * Case: connect is blocked in safe mode and the callback stays unused
 */
HWTEST_F(SafeModeInterceptTest, ConnectBlockedInSafeModeKeepsCallbackClean, TestSize.Level1)
{
    SafeModeChecker::SetBootModeValueForTest(SafeModeChecker::SAFE_MODE_PARAM_VALUE);
    auto callback = std::make_shared<TestConnectCallback>();
    int32_t ret = DriverExtensionController::GetInstance().ConnectDriverExtension("com.test.bundle", "TestAbility",
        callback, 1);
    EXPECT_EQ(ret, EDM_ERR_SERVICE_NOT_BOUND);
    EXPECT_FALSE(callback->HasConnectionInfo());
}

/*
 * Feature: safe mode launch interception
 * Function: DriverExtensionController::ConnectDriverExtension
 * Case: connect is not blocked when the system is in normal mode
 */
HWTEST_F(SafeModeInterceptTest, ConnectAllowedWhenNotSafeMode, TestSize.Level1)
{
    SafeModeChecker::SetBootModeValueForTest("charger");
    auto callback = std::make_shared<TestConnectCallback>();
    int32_t ret = DriverExtensionController::GetInstance().ConnectDriverExtension("com.test.bundle", "TestAbility",
        callback, 1);
    EXPECT_NE(ret, EDM_ERR_SERVICE_NOT_BOUND);
    EXPECT_TRUE(callback->HasConnectionInfo());
}
} // namespace ExternalDeviceManager
} // namespace OHOS
