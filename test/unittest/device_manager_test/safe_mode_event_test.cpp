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
#include "driver_report_sys_event.h"

namespace OHOS {
namespace ExternalDeviceManager {
using namespace testing::ext;

class SafeModeEventTest : public testing::Test {
public:
    void SetUp() override
    {
        ExtDevReportSysEvent::SetSafeModeWriterForTest(nullptr);
    }
    void TearDown() override
    {
        ExtDevReportSysEvent::SetSafeModeWriterForTest(nullptr);
    }
};

/*
 * Feature: safe mode block event
 * Function: ExtDevReportSysEvent::ReportSafeModeBlockEvent
 * Case: all block fields are reported
 */
HWTEST_F(SafeModeEventTest, ReportContainsAllFields, TestSize.Level1)
{
    SafeModeBlockInfo captured;
    int32_t reportCount = 0;
    ExtDevReportSysEvent::SetSafeModeWriterForTest([&captured, &reportCount](const SafeModeBlockInfo &info) {
        captured = info;
        reportCount++;
        return static_cast<int32_t>(EDM_OK);
    });
    SafeModeBlockInfo info("com.test.bundle", "TestAbility", 1234, 1, "safe_mode");
    int32_t ret = ExtDevReportSysEvent::ReportSafeModeBlockEvent(info);
    EXPECT_EQ(ret, EDM_OK);
    EXPECT_EQ(reportCount, 1);
    EXPECT_EQ(captured.bundleName, "com.test.bundle");
    EXPECT_EQ(captured.abilityName, "TestAbility");
    EXPECT_EQ(captured.deviceId, 1234U);
    EXPECT_EQ(captured.operatType, 1);
    EXPECT_EQ(captured.reason, "safe_mode");
}

/*
 * Feature: safe mode block event
 * Function: ExtDevReportSysEvent::ReportSafeModeBlockEvent
 * Case: event writer failure is returned to the caller
 */
HWTEST_F(SafeModeEventTest, ReportFailureReturnsError, TestSize.Level1)
{
    ExtDevReportSysEvent::SetSafeModeWriterForTest([](const SafeModeBlockInfo &info) {
        return -1;
    });
    SafeModeBlockInfo info("com.test.bundle", "TestAbility", 0, 1, "safe_mode");
    EXPECT_NE(ExtDevReportSysEvent::ReportSafeModeBlockEvent(info), EDM_OK);
}
} // namespace ExternalDeviceManager
} // namespace OHOS
