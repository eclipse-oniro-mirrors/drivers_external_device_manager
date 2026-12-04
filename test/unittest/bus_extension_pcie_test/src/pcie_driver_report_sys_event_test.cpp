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
#include <string>
#include <vector>

#include "bus_extension/pcie/common/pcie_driver_types.h"
#include "pcie_driver_report_sys_event.h"

namespace OHOS {
namespace ExternalDeviceManager {
using namespace std;
using namespace testing::ext;

namespace {
constexpr int32_t TEST_ALIAS_SCORE = 2;

PcieDriverPolicyDecision MakeDecision(bool passed, const std::string &boardId, const std::string &moduleName)
{
    PcieDriverPolicyDecision decision;
    decision.checkPassed = passed;
    decision.boardId = boardId;
    decision.moduleName = moduleName;
    decision.driverPath = "/sandbox/driver.ko";
    decision.aliasMatched = "pci:v000010ECd00008168*";
    decision.aliasScore = TEST_ALIAS_SCORE;
    decision.blockReason = PcieDriverFailureReason::ALIAS_NOT_MATCHED;
    return decision;
}

PcieDriverLoadResult MakeLoadResult(const std::string &boardId, int32_t statusCode, const std::string &moduleName)
{
    PcieDriverLoadResult loadResult;
    loadResult.driverIdentity.boardId = boardId;
    loadResult.driverIdentity.moduleName = moduleName;
    loadResult.driverIdentity.driverPath = "/sandbox/driver.ko";
    loadResult.statusCode = statusCode;
    loadResult.statusMessage = "load message";
    return loadResult;
}
} // namespace

class PcieDriverReportSysEventTest : public testing::Test {
public:
    void SetUp() override {}
    void TearDown() override {}
};

HWTEST_F(PcieDriverReportSysEventTest, ReportDecisionTest, TestSize.Level1)
{
    auto decision = MakeDecision(true, "board-a", "main");
    PcieDriverReportSysEvent::ReportDecision(decision, "main", "ok");
    SUCCEED();
}

HWTEST_F(PcieDriverReportSysEventTest, ReportReconcileRoundEmptyTest, TestSize.Level1)
{
    PcieDriverReportSysEvent::ReportReconcileRound({}, {});
    SUCCEED();
}

HWTEST_F(PcieDriverReportSysEventTest, ReportReconcileRoundDecisionNotPassedTest, TestSize.Level1)
{
    auto decision = MakeDecision(false, "board-a", "main");
    PcieDriverReportSysEvent::ReportReconcileRound({decision}, {});
    SUCCEED();
}

HWTEST_F(PcieDriverReportSysEventTest, ReportReconcileRoundDecisionPassedWithoutResultTest, TestSize.Level1)
{
    auto decision = MakeDecision(true, "board-a", "main");
    PcieDriverReportSysEvent::ReportReconcileRound({decision}, {});
    SUCCEED();
}

HWTEST_F(PcieDriverReportSysEventTest, ReportReconcileRoundDecisionWithMatchingResultTest, TestSize.Level1)
{
    auto decision = MakeDecision(true, "board-a", "main");
    auto loadResult = MakeLoadResult("board-a", 1, "main");
    PcieDriverReportSysEvent::ReportReconcileRound({decision}, {loadResult});
    SUCCEED();
}

HWTEST_F(PcieDriverReportSysEventTest, ReportReconcileRoundUnmatchedLoadResultTest, TestSize.Level1)
{
    auto decision = MakeDecision(true, "board-a", "main");
    auto loadResult = MakeLoadResult("board-b", 1, "other");
    PcieDriverReportSysEvent::ReportReconcileRound({decision}, {loadResult});
    SUCCEED();
}

HWTEST_F(PcieDriverReportSysEventTest, ReportReconcileRoundStatusCodeZeroTest, TestSize.Level1)
{
    auto loadResult = MakeLoadResult("board-a", 0, "main");
    PcieDriverReportSysEvent::ReportReconcileRound({}, {loadResult});
    SUCCEED();
}

} // namespace ExternalDeviceManager
} // namespace OHOS