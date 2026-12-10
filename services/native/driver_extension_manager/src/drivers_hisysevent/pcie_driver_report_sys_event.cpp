/**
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

#include "pcie_driver_report_sys_event.h"

#include "hisysevent.h"
#include "hilog_wrapper.h"
#include "driver_report_sys_event.h"
#include "bus_extension/pcie/common/pcie_driver_types.h"

using namespace OHOS::HiviewDFX;

namespace OHOS {
namespace ExternalDeviceManager {

namespace {
/* Reuses the generic EXT_DEVICE_EVENT (already registered on all ROMs) instead of a dedicated
 * PCIE_MATCH_EVENT. PCIE-specific fields are packed into MESSAGE as a self-describing
 * "key=value;key=value" string so readers do not need a positional mapping table.
 *
 * EXT_DEVICE_EVENT is defined at CRITICAL level (hisysevent.yaml); PCIe match events therefore
 * inherit CRITICAL (the removed PCIE_MATCH_EVENT was MINOR). This matches the existing USB
 * device-match reporting (OPERAT_TYPE=DRIVER_DEVICE_MATCH), which already uses EXT_DEVICE_EVENT at
 * CRITICAL; OPERAT_TYPE distinguishes the scenario, not the level. */
constexpr const char* EVENT_NAME = "EXT_DEVICE_EVENT";

/* Escape the field separators (';', '=') and the escape char ('\\') so a value containing them
 * cannot corrupt the "key=value;key=value" layout. Readers unescape in reverse order:
 * "\;" -> ';', "\=" -> '=', "\\" -> '\'. */
void AppendField(std::string &message, const char *key, const std::string &value)
{
    if (value.empty()) {
        return;
    }
    if (!message.empty()) {
        message += ';';
    }
    message += key;
    message += '=';
    for (char ch : value) {
        if (ch == '\\' || ch == ';' || ch == '=') {
            message += '\\';
        }
        message += ch;
    }
}

std::string BuildMessage(const std::string &reportType, const PcieDriverPolicyDecision &decision,
    const std::string &statusMessage)
{
    std::string message;
    AppendField(message, "stage", reportType);
    AppendField(message, "board", decision.boardId);
    AppendField(message, "alias", decision.aliasMatched);
    AppendField(message, "aliasScore", std::to_string(decision.aliasScore));
    AppendField(message, "boundDriver", decision.boardHasBoundDriver ? "1" : "0");
    AppendField(message, "blockReason", PcieDriverFailureReasonToString(decision.blockReason));
    AppendField(message, "status", statusMessage);
    return message;
}

bool ReportDecisionLoadResults(const PcieDriverPolicyDecision &decision,
    const std::vector<PcieDriverLoadResult> &loadResults, std::vector<bool> &reportedResults)
{
    if (!decision.checkPassed) {
        return false;
    }
    bool loadResultReported = false;
    for (size_t resultIndex = 0; resultIndex < loadResults.size(); ++resultIndex) {
        const auto &loadResult = loadResults[resultIndex];
        if (loadResult.driverIdentity.boardId != decision.boardId) {
            continue;
        }
        PcieDriverReportSysEvent::ReportDecision(decision, loadResult.driverIdentity.moduleName,
            loadResult.statusMessage, loadResult.statusCode, "REPORT_LOAD_RESULT");
        loadResultReported = true;
        reportedResults[resultIndex] = true;
    }
    return loadResultReported;
}
}

void PcieDriverReportSysEvent::ReportDecision(const PcieDriverPolicyDecision& decision,
    const std::string& moduleName, const std::string& statusMessage, int32_t errCode,
    const std::string& reportType)
{
    std::string message = BuildMessage(reportType, decision, statusMessage);
    int32_t reportStatus = HiSysEventWrite(
        HiSysEvent::Domain::EXTERNAL_DEVICE, EVENT_NAME,
        HiSysEvent::EventType::STATISTIC,
        "OPERAT_TYPE", static_cast<int32_t>(PCIE_DEVICE_MATCH),
        "DRIVER_NAME", moduleName,
        "MESSAGE", message,
        "ERR_CODE", errCode);
    if (reportStatus != 0) {
        EDM_LOGW(MODULE_SERVICE, "EXT_DEVICE_EVENT ReportDecision failed ret=%{public}d", reportStatus);
    }
}

void PcieDriverReportSysEvent::ReportReconcileRound(const std::vector<PcieDriverPolicyDecision>& decisions,
    const std::vector<PcieDriverLoadResult>& loadResults)
{
    std::vector<bool> reportedResults(loadResults.size(), false);
    for (const auto& decision : decisions) {
        if (decision.checkPassed) {
            ReportDecision(decision, decision.moduleName, "matched", 0, "REPORT_DECISION");
            ReportDecisionLoadResults(decision, loadResults, reportedResults);
            continue;
        }
        ReportDecision(decision, decision.moduleName, "blocked_by_policy",
            static_cast<int32_t>(decision.blockReason));
    }
    for (size_t resultIndex = 0; resultIndex < loadResults.size(); ++resultIndex) {
        const auto &loadResult = loadResults[resultIndex];
        if (reportedResults[resultIndex] || loadResult.statusCode == 0) {
            continue;
        }
        PcieDriverPolicyDecision failureDecision;
        failureDecision.boardId = loadResult.driverIdentity.boardId;
        failureDecision.driverPath = loadResult.driverIdentity.driverPath;
        failureDecision.blockReason = PcieDriverFailureReason::LOAD_FAILED;
        std::string statusMessage = loadResult.statusMessage + " [status=" +
            std::to_string(loadResult.statusCode) + "]";
        ReportDecision(failureDecision, loadResult.driverIdentity.moduleName, statusMessage,
            loadResult.statusCode, "REPORT_LOAD_RESULT");
    }
}

} // namespace ExternalDeviceManager
} // namespace OHOS
