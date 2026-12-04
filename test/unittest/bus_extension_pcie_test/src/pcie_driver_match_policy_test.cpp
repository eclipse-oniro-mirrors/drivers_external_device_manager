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

#include "bus_extension/pcie/policy/pcie_driver_match_policy.h"

namespace OHOS {
namespace ExternalDeviceManager {
using namespace std;
using namespace testing::ext;

namespace {
const char TEST_MODALIAS[] = "pci:v000010ECd00008168sv00000001sd00000001bc02sc00i00";
const char TEST_ALIAS[] = "pci:v000010ECd00008168*";
const char TEST_KABI[] = "HongMengKernel-1.1.160";
const char TEST_RELEASE[] = "6.6.127-oh";
constexpr int64_t TEST_DRIVER_MTIME = 100;
} // namespace

class PcieDriverMatchPolicyTest : public testing::Test {
public:
    void SetUp() override {}
    void TearDown() override {}
};

HWTEST_F(PcieDriverMatchPolicyTest, ScoreAliasFullySpecifiedTest, TestSize.Level1)
{
    EXPECT_EQ(PcieDriverMatchPolicy::ScoreAlias("pci:v000010ECd00008168sv00000001sd00000001bc02sc00i00"), 7);
    EXPECT_EQ(PcieDriverMatchPolicy::ScoreAlias(TEST_ALIAS), 2);
    EXPECT_EQ(PcieDriverMatchPolicy::ScoreAlias("pci:v*"), 0);
}

HWTEST_F(PcieDriverMatchPolicyTest, ScoreAliasNonPciTest, TestSize.Level1)
{
    EXPECT_EQ(PcieDriverMatchPolicy::ScoreAlias("not-a-pci-alias"), 0);
    EXPECT_EQ(PcieDriverMatchPolicy::ScoreAlias(""), 0);
}

HWTEST_F(PcieDriverMatchPolicyTest, KernelReleaseMatchesTest, TestSize.Level1)
{
    EXPECT_TRUE(PcieDriverMatchPolicy::KernelReleaseMatches("6.6.127-oh", "6.6.127-oh"));
    EXPECT_TRUE(PcieDriverMatchPolicy::KernelReleaseMatches("6.6.127-oh SMP preempt mod_unload", "6.6.127-oh"));
    EXPECT_FALSE(PcieDriverMatchPolicy::KernelReleaseMatches("6.6.127-oh", "6.6.128-oh"));
}

HWTEST_F(PcieDriverMatchPolicyTest, KernelReleaseMatchesEmptyTest, TestSize.Level1)
{
    EXPECT_FALSE(PcieDriverMatchPolicy::KernelReleaseMatches("", "6.6.127-oh"));
    EXPECT_FALSE(PcieDriverMatchPolicy::KernelReleaseMatches("6.6.127-oh", ""));
    EXPECT_FALSE(PcieDriverMatchPolicy::KernelReleaseMatches("", ""));
}

HWTEST_F(PcieDriverMatchPolicyTest, DslAllowedTest, TestSize.Level1)
{
    KernelSecurityContext context;
    context.dslAvailable = false;
    EXPECT_FALSE(PcieDriverMatchPolicy::DslAllowed(context));

    context.dslAvailable = true;
    context.dslSafetyLevel = "1";
    EXPECT_TRUE(PcieDriverMatchPolicy::DslAllowed(context));

    context.dslSafetyLevel = "0";
    EXPECT_FALSE(PcieDriverMatchPolicy::DslAllowed(context));
}

HWTEST_F(PcieDriverMatchPolicyTest, DependencyMetTest, TestSize.Level1)
{
    PcieDriverMetadata metadata;
    EXPECT_TRUE(PcieDriverMatchPolicy::DependencyMet(metadata, {}));

    metadata.depends = {"a", "b"};
    EXPECT_TRUE(PcieDriverMatchPolicy::DependencyMet(metadata, {"a", "b"}));
    EXPECT_FALSE(PcieDriverMatchPolicy::DependencyMet(metadata, {"a"}));
}

HWTEST_F(PcieDriverMatchPolicyTest, DependencyMetNormalizesNamesTest, TestSize.Level1)
{
    PcieDriverMetadata metadata;
    metadata.depends = {"foo-bar"};
    EXPECT_TRUE(PcieDriverMatchPolicy::DependencyMet(metadata, {"foo_bar"}));
}

HWTEST_F(PcieDriverMatchPolicyTest, IsDuplicateTest, TestSize.Level1)
{
    PcieDriverMetadata metadata;
    metadata.moduleName = "foo";
    EXPECT_TRUE(PcieDriverMatchPolicy::IsDuplicate(metadata, {"foo"}));
    EXPECT_FALSE(PcieDriverMatchPolicy::IsDuplicate(metadata, {"bar"}));
}

HWTEST_F(PcieDriverMatchPolicyTest, IsDuplicateEmptyModuleNameTest, TestSize.Level1)
{
    PcieDriverMetadata metadata;
    metadata.moduleName = "";
    EXPECT_FALSE(PcieDriverMatchPolicy::IsDuplicate(metadata, {"foo"}));
}

HWTEST_F(PcieDriverMatchPolicyTest, IsDuplicateNormalizesNamesTest, TestSize.Level1)
{
    PcieDriverMetadata metadata;
    metadata.moduleName = "foo-bar";
    EXPECT_TRUE(PcieDriverMatchPolicy::IsDuplicate(metadata, {"foo_bar"}));
}

HWTEST_F(PcieDriverMatchPolicyTest, AliasMatchesTest, TestSize.Level1)
{
    PcieDeviceInfo board;
    board.modalias = TEST_MODALIAS;
    board.isModaliasValid = true;

    PcieDriverMetadata metadata;
    metadata.isParseable = true;
    metadata.aliases = {TEST_ALIAS};

    std::string matchedAlias;
    int32_t aliasScore = -1;
    EXPECT_TRUE(PcieDriverMatchPolicy::AliasMatches(board, metadata, matchedAlias, aliasScore));
    EXPECT_EQ(matchedAlias, TEST_ALIAS);
    EXPECT_EQ(aliasScore, 2);
}

HWTEST_F(PcieDriverMatchPolicyTest, AliasMatchesInvalidModaliasTest, TestSize.Level1)
{
    PcieDeviceInfo board;
    board.modalias = TEST_MODALIAS;
    board.isModaliasValid = false;

    PcieDriverMetadata metadata;
    metadata.isParseable = true;
    metadata.aliases = {TEST_ALIAS};

    std::string matchedAlias;
    int32_t aliasScore = -1;
    EXPECT_FALSE(PcieDriverMatchPolicy::AliasMatches(board, metadata, matchedAlias, aliasScore));
    EXPECT_EQ(aliasScore, 0);
}

HWTEST_F(PcieDriverMatchPolicyTest, KabiMatchesTest, TestSize.Level1)
{
    KernelSecurityContext context;
    context.kernelVersionAvailable = true;
    context.kernelVersion = TEST_KABI;
    context.kernelReleaseAvailable = true;
    context.kernelRelease = TEST_RELEASE;

    PcieDriverMetadata metadata;
    metadata.kabi = TEST_KABI;
    EXPECT_TRUE(PcieDriverMatchPolicy::KabiMatches(metadata, context));
}

HWTEST_F(PcieDriverMatchPolicyTest, KabiMatchesVermagicFallbackTest, TestSize.Level1)
{
    KernelSecurityContext context;
    context.kernelVersionAvailable = true;
    context.kernelVersion = TEST_KABI;
    context.kernelReleaseAvailable = true;
    context.kernelRelease = TEST_RELEASE;

    PcieDriverMetadata metadata;
    metadata.kabi = "mismatch";
    metadata.vermagic = TEST_RELEASE;
    EXPECT_TRUE(PcieDriverMatchPolicy::KabiMatches(metadata, context));
}

HWTEST_F(PcieDriverMatchPolicyTest, KabiMatchesMismatchTest, TestSize.Level1)
{
    KernelSecurityContext context;
    context.kernelVersionAvailable = true;
    context.kernelVersion = TEST_KABI;
    context.kernelReleaseAvailable = true;
    context.kernelRelease = TEST_RELEASE;

    PcieDriverMetadata metadata;
    metadata.kabi = "mismatch";
    metadata.vermagic = "6.6.127-oh-other";
    EXPECT_FALSE(PcieDriverMatchPolicy::KabiMatches(metadata, context));
}

HWTEST_F(PcieDriverMatchPolicyTest, PathWithinSandboxEmptyInputTest, TestSize.Level1)
{
    EXPECT_FALSE(PcieDriverMatchPolicy::PathWithinSandbox("", "/sandbox"));
    EXPECT_FALSE(PcieDriverMatchPolicy::PathWithinSandbox("/sandbox/driver.ko", ""));
}

HWTEST_F(PcieDriverMatchPolicyTest, PathWithinSandboxNonexistentTest, TestSize.Level1)
{
    EXPECT_FALSE(PcieDriverMatchPolicy::PathWithinSandbox("/no/such/driver.ko", "/no/such/sandbox"));
}

HWTEST_F(PcieDriverMatchPolicyTest, IsBetterDecisionAliasScoreTest, TestSize.Level1)
{
    PcieDriverPolicyDecision high;
    high.aliasScore = 5;
    PcieDriverPolicyDecision low;
    low.aliasScore = 3;
    EXPECT_TRUE(PcieDriverMatchPolicy::IsBetterDecision(high, low));
    EXPECT_FALSE(PcieDriverMatchPolicy::IsBetterDecision(low, high));
}

HWTEST_F(PcieDriverMatchPolicyTest, IsBetterDecisionKabiPrecisionTest, TestSize.Level1)
{
    PcieDriverPolicyDecision first;
    first.aliasScore = 1;
    first.kabiMatched = true;
    first.vermagicMatched = true;
    first.kabiAvailable = true;

    PcieDriverPolicyDecision second;
    second.aliasScore = 1;
    second.kabiMatched = true;
    second.vermagicMatched = false;
    second.kabiAvailable = true;

    EXPECT_TRUE(PcieDriverMatchPolicy::IsBetterDecision(first, second));
}

HWTEST_F(PcieDriverMatchPolicyTest, IsBetterDecisionMtimeTest, TestSize.Level1)
{
    PcieDriverPolicyDecision first;
    first.aliasScore = 1;
    first.driverMtime = 200;
    PcieDriverPolicyDecision second;
    second.aliasScore = 1;
    second.driverMtime = 100;
    EXPECT_TRUE(PcieDriverMatchPolicy::IsBetterDecision(first, second));
}

HWTEST_F(PcieDriverMatchPolicyTest, IsBetterDecisionPathTest, TestSize.Level1)
{
    PcieDriverPolicyDecision first;
    first.aliasScore = 1;
    first.driverPath = "/a";
    PcieDriverPolicyDecision second;
    second.aliasScore = 1;
    second.driverPath = "/b";
    EXPECT_TRUE(PcieDriverMatchPolicy::IsBetterDecision(first, second));
    EXPECT_FALSE(PcieDriverMatchPolicy::IsBetterDecision(second, first));
}

HWTEST_F(PcieDriverMatchPolicyTest, RankDecisionsSingleWinnerPerBoardTest, TestSize.Level1)
{
    std::vector<PcieDriverPolicyDecision> decisions;
    auto makeDecision = [](const std::string &path, int32_t score, int64_t mtime) {
        PcieDriverPolicyDecision decision;
        decision.boardId = "board";
        decision.driverPath = path;
        decision.checkPassed = true;
        decision.aliasScore = score;
        decision.driverMtime = mtime;
        return decision;
    };
    decisions.push_back(makeDecision("/a", 2, 10));
    decisions.push_back(makeDecision("/b", 5, 10));
    decisions.push_back(makeDecision("/c", 3, 10));

    PcieDriverMatchPolicy::RankDecisions(decisions);

    EXPECT_EQ(decisions[0].driverPath, "/b");
    EXPECT_TRUE(decisions[0].checkPassed);
    EXPECT_FALSE(decisions[1].checkPassed);
    EXPECT_EQ(decisions[1].blockReason, PcieDriverFailureReason::LOWER_PRECISION);
    EXPECT_FALSE(decisions[2].checkPassed);
    EXPECT_EQ(decisions[2].blockReason, PcieDriverFailureReason::LOWER_PRECISION);
}

HWTEST_F(PcieDriverMatchPolicyTest, RankDecisionsDistinctBoardsTest, TestSize.Level1)
{
    std::vector<PcieDriverPolicyDecision> decisions;
    PcieDriverPolicyDecision first;
    first.boardId = "board-a";
    first.checkPassed = true;
    first.aliasScore = 5;
    PcieDriverPolicyDecision second;
    second.boardId = "board-b";
    second.checkPassed = true;
    second.aliasScore = 3;
    decisions.push_back(first);
    decisions.push_back(second);

    PcieDriverMatchPolicy::RankDecisions(decisions);

    EXPECT_TRUE(decisions[0].checkPassed);
    EXPECT_TRUE(decisions[1].checkPassed);
}

HWTEST_F(PcieDriverMatchPolicyTest, EvaluateSkipsInvalidModaliasTest, TestSize.Level1)
{
    PcieDriverPolicyInput input;
    PcieDeviceInfo board;
    board.isModaliasValid = false;
    input.boardRecords = {board};
    PcieDriverMatchPolicy policy;
    auto decisions = policy.Evaluate(input);
    EXPECT_TRUE(decisions.empty());
}

HWTEST_F(PcieDriverMatchPolicyTest, EvaluateAlreadyBoundTest, TestSize.Level1)
{
    PcieDriverPolicyInput input;
    PcieDeviceInfo board;
    board.boardId = "0000:01:00.0";
    board.isModaliasValid = true;
    board.boundDriver = "ixgbe";
    input.boardRecords = {board};

    PcieDriverMatchPolicy policy;
    auto decisions = policy.Evaluate(input);
    ASSERT_EQ(decisions.size(), 1u);
    EXPECT_TRUE(decisions[0].boardHasBoundDriver);
    EXPECT_EQ(decisions[0].blockReason, PcieDriverFailureReason::ALREADY_BOUND);
}

namespace {
PcieDriverPolicyInput MakePolicyInput(bool dslAllowed, const std::string &alias, const std::string &kabi,
    const std::string &vermagic, const std::vector<std::string> &depends, const std::vector<std::string> &loadedModules,
    const std::string &moduleName)
{
    PcieDriverPolicyInput input;
    PcieDeviceInfo board;
    board.boardId = "0000:01:00.0";
    board.modalias = TEST_MODALIAS;
    board.isModaliasValid = true;
    input.boardRecords = {board};

    PcieDriverCandidate candidate;
    candidate.driver.isValid = true;
    candidate.driver.driverPath = "/no/such/driver.ko";
    candidate.driver.mtime = TEST_DRIVER_MTIME;
    candidate.metadata.isParseable = true;
    candidate.metadata.aliases = {alias};
    candidate.metadata.kabi = kabi;
    candidate.metadata.vermagic = vermagic;
    candidate.metadata.depends = depends;
    candidate.metadata.moduleName = moduleName;
    input.driverCandidates = {candidate};

    input.securityContext.dslAvailable = true;
    input.securityContext.dslSafetyLevel = dslAllowed ? "1" : "0";
    input.securityContext.kernelVersionAvailable = true;
    input.securityContext.kernelVersion = TEST_KABI;
    input.securityContext.kernelReleaseAvailable = true;
    input.securityContext.kernelRelease = TEST_RELEASE;
    input.loadedModules = loadedModules;
    input.dependencySnapshot = {};
    input.sandboxRoot = "/no/such/sandbox";
    return input;
}
} // namespace

HWTEST_F(PcieDriverMatchPolicyTest, EvaluateDslDeniedTest, TestSize.Level1)
{
    auto input = MakePolicyInput(false, TEST_ALIAS, TEST_KABI, TEST_RELEASE, {}, {}, "driver");
    PcieDriverMatchPolicy policy;
    auto decisions = policy.Evaluate(input);
    ASSERT_EQ(decisions.size(), 1u);
    EXPECT_EQ(decisions[0].blockReason, PcieDriverFailureReason::DSL_DENIED);
}

HWTEST_F(PcieDriverMatchPolicyTest, EvaluateAliasNotMatchedTest, TestSize.Level1)
{
    auto input = MakePolicyInput(true, "pci:v0000FFFFd*", TEST_KABI, TEST_RELEASE, {}, {}, "driver");
    PcieDriverMatchPolicy policy;
    auto decisions = policy.Evaluate(input);
    ASSERT_EQ(decisions.size(), 1u);
    EXPECT_EQ(decisions[0].blockReason, PcieDriverFailureReason::ALIAS_NOT_MATCHED);
}

HWTEST_F(PcieDriverMatchPolicyTest, EvaluateKabiMismatchTest, TestSize.Level1)
{
    auto input = MakePolicyInput(true, TEST_ALIAS, "", "", {}, {}, "driver");
    PcieDriverMatchPolicy policy;
    auto decisions = policy.Evaluate(input);
    ASSERT_EQ(decisions.size(), 1u);
    EXPECT_EQ(decisions[0].blockReason, PcieDriverFailureReason::KABI_MISMATCH);
}

HWTEST_F(PcieDriverMatchPolicyTest, EvaluateDependencyFailedTest, TestSize.Level1)
{
    auto input = MakePolicyInput(true, TEST_ALIAS, TEST_KABI, TEST_RELEASE, {"missing"}, {}, "driver");
    PcieDriverMatchPolicy policy;
    auto decisions = policy.Evaluate(input);
    ASSERT_EQ(decisions.size(), 1u);
    EXPECT_EQ(decisions[0].blockReason, PcieDriverFailureReason::DEPENDENCY_FAILED);
}

HWTEST_F(PcieDriverMatchPolicyTest, EvaluateDuplicateLoadedTest, TestSize.Level1)
{
    auto input = MakePolicyInput(true, TEST_ALIAS, TEST_KABI, TEST_RELEASE, {}, {"driver"}, "driver");
    PcieDriverMatchPolicy policy;
    auto decisions = policy.Evaluate(input);
    ASSERT_EQ(decisions.size(), 1u);
    EXPECT_TRUE(decisions[0].skipAlreadyLoaded);
    EXPECT_EQ(decisions[0].blockReason, PcieDriverFailureReason::DUPLICATE_LOADED);
}

HWTEST_F(PcieDriverMatchPolicyTest, EvaluatePathEscapeTest, TestSize.Level1)
{
    auto input = MakePolicyInput(true, TEST_ALIAS, TEST_KABI, TEST_RELEASE, {}, {}, "driver");
    PcieDriverMatchPolicy policy;
    auto decisions = policy.Evaluate(input);
    ASSERT_EQ(decisions.size(), 1u);
    EXPECT_EQ(decisions[0].blockReason, PcieDriverFailureReason::PATH_ESCAPE);
}

} // namespace ExternalDeviceManager
} // namespace OHOS