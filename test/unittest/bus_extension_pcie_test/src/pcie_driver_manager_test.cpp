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
#include <cstdlib>
#include <fcntl.h>
#include <set>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

#define private public
#include "bus_extension/pcie/manager/pcie_driver_manager.h"
#include "bus_extension/pcie/modprobe/pcie_driver_module_index.h"
#undef private

namespace OHOS {
namespace ExternalDeviceManager {
using namespace std;
using namespace testing::ext;

namespace {
const char TEST_KABI[] = "HongMengKernel-1.1.160";

class PcieTempDir {
public:
    PcieTempDir()
    {
        char tmpl[] = "/data/local/tmp/edm_pcie_ut_XXXXXX";
        char *dir = mkdtemp(tmpl);
        if (dir != nullptr) {
            path_ = dir;
        }
    }

    ~PcieTempDir()
    {
        if (!path_.empty()) {
            rmdir(path_.c_str());
        }
    }

    bool Valid() const
    {
        return !path_.empty();
    }

    const std::string &Path() const
    {
        return path_;
    }

private:
    std::string path_;
};

PcieDriverMetadata MakeMetadata(const std::string &moduleName, const std::string &driverPath)
{
    PcieDriverMetadata metadata;
    metadata.moduleName = moduleName;
    metadata.driverPath = driverPath;
    metadata.kabi = TEST_KABI;
    return metadata;
}

PcieDriverManagerConfig MakeConfig(const std::string &sandboxRoot)
{
    PcieDriverManagerConfig config;
    config.sandboxRoot = sandboxRoot;
    return config;
}
} // namespace

class PcieDriverManagerTest : public testing::Test {
public:
    void SetUp() override {}
    void TearDown() override {}
};

HWTEST_F(PcieDriverManagerTest, MatchBoardDriversMissingParserTest, TestSize.Level1)
{
    PcieDriverManagerDeps deps;
    PcieDriverManagerConfig config = MakeConfig("/tmp");

    PcieDriverManager manager(deps, config);
    auto result = manager.MatchBoardDrivers({});
    EXPECT_EQ(result.statusMessage, "dependency_missing");
    EXPECT_FALSE(result.matchingSucceeded);
}

HWTEST_F(PcieDriverManagerTest, MatchBoardDriversMissingPolicyEvaluatorTest, TestSize.Level1)
{
    PcieDriverManagerDeps deps;
    deps.parser = [](const PcieDriverRecord &) { return PcieDriverMetadataResult {}; };
    PcieDriverManagerConfig config = MakeConfig("/tmp");

    PcieDriverManager manager(deps, config);
    auto result = manager.MatchBoardDrivers({});
    EXPECT_EQ(result.statusMessage, "dependency_missing");
    EXPECT_FALSE(result.matchingSucceeded);
}

HWTEST_F(PcieDriverManagerTest, MatchBoardDriversSandboxScanFailedTest, TestSize.Level1)
{
    PcieDriverManagerDeps deps;
    deps.parser = [](const PcieDriverRecord &) { return PcieDriverMetadataResult {}; };
    deps.policyEvaluator = [](const PcieDriverPolicyInput &) { return std::vector<PcieDriverPolicyDecision> {}; };
    PcieDriverManagerConfig config = MakeConfig("/definitely/not/existing/sandbox");

    PcieDriverManager manager(deps, config);
    auto result = manager.MatchBoardDrivers({});
    EXPECT_EQ(result.statusMessage, "sandbox_scan_failed");
    EXPECT_FALSE(result.matchingSucceeded);
}

HWTEST_F(PcieDriverManagerTest, MatchBoardDriversModprobeScanFailedTest, TestSize.Level1)
{
    PcieTempDir sandbox;
    if (!sandbox.Valid()) {
        GTEST_SKIP() << "cannot create temporary directory";
    }

    PcieDriverManagerDeps deps;
    deps.parser = [](const PcieDriverRecord &) { return PcieDriverMetadataResult {}; };
    deps.policyEvaluator = [](const PcieDriverPolicyInput &) { return std::vector<PcieDriverPolicyDecision> {}; };
    PcieDriverModprobeConfig failedConfig;
    failedConfig.loadSucceeded = false;
    deps.modprobeConfigLoader = [failedConfig](const std::string &) { return failedConfig; };
    PcieDriverManagerConfig config = MakeConfig(sandbox.Path());

    PcieDriverManager manager(deps, config);
    auto result = manager.MatchBoardDrivers({});
    EXPECT_EQ(result.statusMessage, "modprobe_scan_failed");
    EXPECT_FALSE(result.matchingSucceeded);
}

HWTEST_F(PcieDriverManagerTest, GroupCandidatesTest, TestSize.Level1)
{
    std::vector<PcieDriverPolicyDecision> decisions;

    PcieDriverPolicyDecision passed;
    passed.boardId = "board-a";
    passed.checkPassed = true;
    decisions.push_back(passed);

    PcieDriverPolicyDecision lowerPrecision;
    lowerPrecision.boardId = "board-a";
    lowerPrecision.blockReason = PcieDriverFailureReason::LOWER_PRECISION;
    decisions.push_back(lowerPrecision);

    PcieDriverPolicyDecision blocked;
    blocked.boardId = "board-a";
    blocked.blockReason = PcieDriverFailureReason::ALIAS_NOT_MATCHED;
    decisions.push_back(blocked);

    PcieDriverPolicyDecision otherBoard;
    otherBoard.boardId = "board-b";
    otherBoard.checkPassed = true;
    decisions.push_back(otherBoard);

    auto grouped = PcieDriverManager::GroupCandidates(decisions);
    ASSERT_EQ(grouped.size(), 2u);
    EXPECT_EQ(grouped["board-a"].size(), 2u);
    EXPECT_EQ(grouped["board-b"].size(), 1u);
}

HWTEST_F(PcieDriverManagerTest, AddLoadFailureTest, TestSize.Level1)
{
    PcieDriverManagerStatus status;
    PcieDriverManager::AddLoadFailure("/path/driver.ko", PcieDriverLoadStatus::SA_KABI_MISMATCH,
        "kabi mismatch", status, "board-a");

    ASSERT_EQ(status.loadResults.size(), 1u);
    EXPECT_EQ(status.loadResults[0].driverIdentity.driverPath, "/path/driver.ko");
    EXPECT_EQ(status.loadResults[0].driverIdentity.boardId, "board-a");
    EXPECT_EQ(status.loadResults[0].statusCode, static_cast<int32_t>(PcieDriverLoadStatus::SA_KABI_MISMATCH));
    EXPECT_EQ(status.loadResults[0].statusMessage, "kabi mismatch");
}

HWTEST_F(PcieDriverManagerTest, AppendResolvedLoadRequestsDedupTest, TestSize.Level1)
{
    PcieDriverPolicyDecision candidate;
    candidate.boardId = "board-a";

    PcieDriverMetadata metadata = MakeMetadata("main", "/sandbox/main.ko");

    std::vector<PcieDriverResolvedModule> resolvedModules;
    resolvedModules.push_back({&metadata, "opt=1"});
    resolvedModules.push_back({&metadata, "opt=2"});

    std::set<std::string> plannedModuleNames;
    std::vector<PcieDriverLoadItem> loadRequests;
    PcieDriverManager::AppendResolvedLoadRequests(candidate, resolvedModules, plannedModuleNames, &loadRequests);

    ASSERT_EQ(loadRequests.size(), 1u);
    EXPECT_EQ(loadRequests[0].driverIdentity.moduleName, "main");
    EXPECT_EQ(loadRequests[0].driverIdentity.driverPath, "/sandbox/main.ko");
    EXPECT_EQ(loadRequests[0].options, "opt=1");
}

HWTEST_F(PcieDriverManagerTest, AppendResolvedLoadRequestsNullMetadataTest, TestSize.Level1)
{
    PcieDriverPolicyDecision candidate;
    std::vector<PcieDriverResolvedModule> resolvedModules;
    resolvedModules.push_back({nullptr, ""});

    std::set<std::string> plannedModuleNames;
    std::vector<PcieDriverLoadItem> loadRequests;
    PcieDriverManager::AppendResolvedLoadRequests(candidate, resolvedModules, plannedModuleNames, &loadRequests);
    EXPECT_TRUE(loadRequests.empty());
}

HWTEST_F(PcieDriverManagerTest, AppendResolvedLoadRequestsNullTargetTest, TestSize.Level1)
{
    PcieDriverPolicyDecision candidate;
    PcieDriverMetadata metadata = MakeMetadata("main", "/sandbox/main.ko");
    std::vector<PcieDriverResolvedModule> resolvedModules;
    resolvedModules.push_back({&metadata, ""});

    std::set<std::string> plannedModuleNames;
    PcieDriverManager::AppendResolvedLoadRequests(candidate, resolvedModules, plannedModuleNames, nullptr);
    EXPECT_TRUE(plannedModuleNames.count("main") == 1u);
}

HWTEST_F(PcieDriverManagerTest, ValidateResolvedModulesNullMetadataTest, TestSize.Level1)
{
    PcieDriverManagerDeps deps;
    PcieDriverManagerConfig config = MakeConfig("/tmp");
    PcieDriverManager manager(deps, config);

    std::vector<PcieDriverResolvedModule> resolvedModules;
    resolvedModules.push_back({nullptr, ""});

    PcieDriverManagerStatus status;
    KernelSecurityContext securityContext;
    EXPECT_TRUE(manager.ValidateResolvedModules(resolvedModules, securityContext, status, "board-a"));
    EXPECT_TRUE(status.loadResults.empty());
}

HWTEST_F(PcieDriverManagerTest, ValidateResolvedModulesKabiMismatchTest, TestSize.Level1)
{
    PcieDriverManagerDeps deps;
    PcieDriverManagerConfig config = MakeConfig("/tmp");
    PcieDriverManager manager(deps, config);

    PcieDriverMetadata metadata = MakeMetadata("main", "/tmp/main.ko");
    std::vector<PcieDriverResolvedModule> resolvedModules;
    resolvedModules.push_back({&metadata, ""});

    PcieDriverManagerStatus status;
    KernelSecurityContext securityContext;
    securityContext.kernelVersionAvailable = true;
    securityContext.kernelVersion = "different-kabi";
    securityContext.kernelReleaseAvailable = false;

    EXPECT_FALSE(manager.ValidateResolvedModules(resolvedModules, securityContext, status, "board-a"));
    ASSERT_EQ(status.loadResults.size(), 1u);
    EXPECT_EQ(status.loadResults[0].statusCode, static_cast<int32_t>(PcieDriverLoadStatus::SA_KABI_MISMATCH));
}

HWTEST_F(PcieDriverManagerTest, ValidateResolvedModulesPathEscapeTest, TestSize.Level1)
{
    PcieDriverManagerDeps deps;
    PcieDriverManagerConfig config = MakeConfig("/no/such/sandbox");
    PcieDriverManager manager(deps, config);

    PcieDriverMetadata metadata = MakeMetadata("main", "/no/such/sandbox/main.ko");
    std::vector<PcieDriverResolvedModule> resolvedModules;
    resolvedModules.push_back({&metadata, ""});

    PcieDriverManagerStatus status;
    KernelSecurityContext securityContext;
    securityContext.kernelVersionAvailable = true;
    securityContext.kernelVersion = TEST_KABI;
    securityContext.kernelReleaseAvailable = false;

    EXPECT_FALSE(manager.ValidateResolvedModules(resolvedModules, securityContext, status, "board-a"));
    ASSERT_EQ(status.loadResults.size(), 1u);
    EXPECT_EQ(status.loadResults[0].statusCode, static_cast<int32_t>(PcieDriverLoadStatus::SA_PATH_ESCAPE));
}

HWTEST_F(PcieDriverManagerTest, FindMetadataByDriverPathTest, TestSize.Level1)
{
    PcieDriverManagerDeps deps;
    PcieDriverManagerConfig config = MakeConfig("/tmp");
    PcieDriverManager manager(deps, config);

    std::vector<PcieDriverMetadata> metadataList;
    metadataList.push_back(MakeMetadata("main", "/sandbox/main.ko"));
    metadataList.push_back(MakeMetadata("dep", "/sandbox/dep.ko"));

    EXPECT_NE(manager.FindMetadataByDriverPath(metadataList, "/sandbox/main.ko"), nullptr);
    EXPECT_EQ(manager.FindMetadataByDriverPath(metadataList, "/sandbox/missing.ko"), nullptr);
}

HWTEST_F(PcieDriverManagerTest, TryBuildCandidateLoadRequestsMetadataMissingTest, TestSize.Level1)
{
    PcieDriverManagerDeps deps;
    PcieDriverManagerConfig config = MakeConfig("/tmp");
    PcieDriverManager manager(deps, config);

    std::vector<PcieDriverMetadata> metadataList;
    PcieDriverModuleIndex moduleIndex;
    moduleIndex.BuildDriverModuleIndex(metadataList);
    PcieDriverManager::DriverLoadRequestContext context {metadataList, moduleIndex, {}, {}};

    PcieDriverPolicyDecision candidate;
    candidate.boardId = "board-a";
    candidate.driverPath = "/sandbox/missing.ko";

    PcieDriverManagerStatus status;
    std::set<std::string> plannedModuleNames;
    std::vector<PcieDriverLoadItem> loadRequests;
    EXPECT_FALSE(manager.TryBuildCandidateLoadRequests(
        candidate, context, plannedModuleNames, status, &loadRequests));
    EXPECT_EQ(candidate.blockReason, PcieDriverFailureReason::METADATA_FAILED);
    EXPECT_FALSE(candidate.checkPassed);
}

HWTEST_F(PcieDriverManagerTest, TryBuildCandidateLoadRequestsDependencyFailedTest, TestSize.Level1)
{
    PcieDriverManagerDeps deps;
    PcieDriverManagerConfig config = MakeConfig("/tmp");
    PcieDriverManager manager(deps, config);

    std::vector<PcieDriverMetadata> metadataList;
    metadataList.push_back(MakeMetadata("main", "/tmp/main.ko"));
    metadataList[0].depends = {"missing"};
    PcieDriverModuleIndex moduleIndex;
    moduleIndex.BuildDriverModuleIndex(metadataList);
    PcieDriverManager::DriverLoadRequestContext context {metadataList, moduleIndex, {}, {}};

    PcieDriverPolicyDecision candidate;
    candidate.boardId = "board-a";
    candidate.driverPath = "/tmp/main.ko";

    PcieDriverManagerStatus status;
    std::set<std::string> plannedModuleNames;
    std::vector<PcieDriverLoadItem> loadRequests;
    EXPECT_FALSE(manager.TryBuildCandidateLoadRequests(
        candidate, context, plannedModuleNames, status, &loadRequests));
    EXPECT_EQ(candidate.blockReason, PcieDriverFailureReason::DEPENDENCY_FAILED);
}

HWTEST_F(PcieDriverManagerTest, BuildLoadRequestsNoCandidateServedTest, TestSize.Level1)
{
    PcieDriverManagerDeps deps;
    PcieDriverManagerConfig config = MakeConfig("/tmp");
    PcieDriverManager manager(deps, config);

    std::vector<PcieDriverMetadata> metadataList;
    PcieDriverModuleIndex moduleIndex;
    PcieDriverManager::DriverLoadRequestContext context {metadataList, moduleIndex, {}, {}};

    std::vector<PcieDriverPolicyDecision> decisions;
    PcieDriverPolicyDecision decision;
    decision.boardId = "board-a";
    decision.checkPassed = true;
    decision.driverPath = "/sandbox/missing.ko";
    decisions.push_back(decision);

    PcieDriverManagerStatus status;
    std::vector<PcieDriverLoadItem> loadRequests;
    manager.BuildLoadRequests(decisions, context, status, &loadRequests);
    EXPECT_TRUE(loadRequests.empty());
    EXPECT_FALSE(decisions[0].checkPassed);
    EXPECT_EQ(decisions[0].blockReason, PcieDriverFailureReason::METADATA_FAILED);
}

} // namespace ExternalDeviceManager
} // namespace OHOS
