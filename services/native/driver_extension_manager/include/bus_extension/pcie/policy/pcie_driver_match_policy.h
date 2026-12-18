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

#ifndef OHOS_EXTERNAL_DEVICE_MANAGER_PCIE_DRIVER_MATCH_POLICY_H
#define OHOS_EXTERNAL_DEVICE_MANAGER_PCIE_DRIVER_MATCH_POLICY_H

#include "bus_extension/pcie/common/pcie_driver_types.h"

#include <string>
#include <vector>

namespace OHOS {
namespace ExternalDeviceManager {

/* Uses PcieDriverPolicyInput to evaluate six gates and rank matches deterministically. */
class PcieDriverMatchPolicy {
public:
    /* Evaluates all board-driver pairs and ranks the results. */
    std::vector<PcieDriverPolicyDecision> Evaluate(const PcieDriverPolicyInput& policyInput);

    static int32_t ScoreAlias(const std::string& alias);
    static bool KernelReleaseMatches(const std::string& moduleVersion,
                                     const std::string& hostRelease);

    /* Gate 1 matches modalias bidirectionally and selects the highest-scoring alias. */
    static bool AliasMatches(const PcieDeviceInfo& board,
                             const PcieDriverMetadata& metadata,
                             std::string& matchedAlias,
                             int32_t& aliasScore);

    /* Gate 2 matches KABI, falling back to vermagic. */
    static bool KabiMatches(const PcieDriverMetadata& metadata,
                            const KernelSecurityContext& securityContext);

    /* Gate 3 checks allowed DSL safety levels. */
    static bool DslAllowed(const KernelSecurityContext& securityContext);

    /* Gate 4 requires all hard dependencies in the snapshot. */
    static bool DependencyMet(const PcieDriverMetadata& metadata,
                             const std::vector<std::string>& dependencySnapshot);

    /* Gate 5 skips loaded or built-in modules. */
    static bool IsDuplicate(const PcieDriverMetadata& metadata,
                            const std::vector<std::string>& loadedModules);

    /* Gate 6 requires the driver path within the sandbox. */
    static bool PathWithinSandbox(const std::string& driverPath,
                                  const std::string& sandboxRoot);

    /* Keep the best candidate per board and mark the rest LOWER_PRECISION. */
    static void RankDecisions(std::vector<PcieDriverPolicyDecision>& decisions);

    /* Compares two candidates using the ranking rules. */
    static bool IsBetterDecision(const PcieDriverPolicyDecision& firstDecision,
                                 const PcieDriverPolicyDecision& secondDecision);

private:
    static int  KabiPrecision(bool kabiMatched, bool vermagicMatched, bool kabiAvailable);

    static bool EvaluateMatchAndSecurityGates(const PcieDeviceInfo& board,
        const PcieDriverRecord& driverFileInfo, const PcieDriverMetadata& driverMetadata,
        const PcieDriverPolicyInput& policyInput, PcieDriverPolicyDecision& decision);
    static bool EvaluateDependencyAndLoadGates(const PcieDeviceInfo& board,
        const PcieDriverRecord& driverFileInfo, const PcieDriverMetadata& driverMetadata,
        const PcieDriverPolicyInput& policyInput, PcieDriverPolicyDecision& decision);
    static void EvaluateBoard(const PcieDeviceInfo& board, const PcieDriverPolicyInput& policyInput,
        std::vector<PcieDriverPolicyDecision>& decisions);
};

} // namespace ExternalDeviceManager
} // namespace OHOS
#endif
