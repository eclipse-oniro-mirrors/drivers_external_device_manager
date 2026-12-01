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

#include "bus_extension/pcie/modprobe/pcie_driver_module_index.h"

namespace OHOS {
namespace ExternalDeviceManager {
using namespace std;
using namespace testing::ext;

namespace {
PcieDriverMetadata MakeModule(const std::string &name, const std::vector<std::string> &depends = {})
{
    PcieDriverMetadata metadata;
    metadata.moduleName = name;
    metadata.depends = depends;
    return metadata;
}
} // namespace

class PcieDriverModuleIndexTest : public testing::Test {
public:
    void SetUp() override {}
    void TearDown() override {}
};

HWTEST_F(PcieDriverModuleIndexTest, ResolveLoadOrderSimpleTest, TestSize.Level1)
{
    std::vector<PcieDriverMetadata> metadataList;
    metadataList.push_back(MakeModule("main"));
    PcieDriverModuleIndex index;
    index.BuildDriverModuleIndex(metadataList);

    auto result = index.ResolveLoadOrder(metadataList[0], {});
    EXPECT_TRUE(result.ok);
    ASSERT_EQ(result.loadOrder.size(), 1u);
    EXPECT_EQ(result.loadOrder[0].metadata->moduleName, "main");
}

HWTEST_F(PcieDriverModuleIndexTest, ResolveLoadOrderWithDependenciesTest, TestSize.Level1)
{
    std::vector<PcieDriverMetadata> metadataList;
    metadataList.push_back(MakeModule("main", {"dep"}));
    metadataList.push_back(MakeModule("dep"));
    PcieDriverModuleIndex index;
    index.BuildDriverModuleIndex(metadataList);

    auto result = index.ResolveLoadOrder(metadataList[0], {});
    EXPECT_TRUE(result.ok);
    ASSERT_EQ(result.loadOrder.size(), 2u);
    EXPECT_EQ(result.loadOrder[0].metadata->moduleName, "dep");
    EXPECT_EQ(result.loadOrder[1].metadata->moduleName, "main");
}

HWTEST_F(PcieDriverModuleIndexTest, ResolveLoadOrderMissingDependencyTest, TestSize.Level1)
{
    std::vector<PcieDriverMetadata> metadataList;
    metadataList.push_back(MakeModule("main", {"missing"}));
    PcieDriverModuleIndex index;
    index.BuildDriverModuleIndex(metadataList);

    auto result = index.ResolveLoadOrder(metadataList[0], {});
    EXPECT_FALSE(result.ok);
    EXPECT_EQ(result.failReason, PcieDriverFailureReason::DEPENDENCY_FAILED);
}

HWTEST_F(PcieDriverModuleIndexTest, ResolveLoadOrderCycleTest, TestSize.Level1)
{
    std::vector<PcieDriverMetadata> metadataList;
    metadataList.push_back(MakeModule("a", {"b"}));
    metadataList.push_back(MakeModule("b", {"a"}));
    PcieDriverModuleIndex index;
    index.BuildDriverModuleIndex(metadataList);

    auto result = index.ResolveLoadOrder(metadataList[0], {});
    EXPECT_FALSE(result.ok);
    EXPECT_EQ(result.failReason, PcieDriverFailureReason::DEPENDENCY_FAILED);
}

HWTEST_F(PcieDriverModuleIndexTest, ResolveLoadOrderDenylistedTest, TestSize.Level1)
{
    PcieDriverModprobeConfig config;
    config.denylistedModules = {"main"};
    std::vector<PcieDriverMetadata> metadataList;
    metadataList.push_back(MakeModule("main"));
    PcieDriverModuleIndex index;
    index.BuildDriverModuleIndex(metadataList, config);

    auto result = index.ResolveLoadOrder(metadataList[0], {});
    EXPECT_FALSE(result.ok);
    EXPECT_TRUE(result.denylisted);
    EXPECT_EQ(result.failReason, PcieDriverFailureReason::POLICY_REJECTED);
}

HWTEST_F(PcieDriverModuleIndexTest, ResolveLoadOrderEmptyModuleNameTest, TestSize.Level1)
{
    PcieDriverModuleIndex index;
    PcieDriverMetadata metadata;
    auto result = index.ResolveLoadOrder(metadata, {});
    EXPECT_FALSE(result.ok);
    EXPECT_EQ(result.failReason, PcieDriverFailureReason::METADATA_FAILED);
}

HWTEST_F(PcieDriverModuleIndexTest, ResolveLoadOrderAlreadyLoadedTest, TestSize.Level1)
{
    std::vector<PcieDriverMetadata> metadataList;
    metadataList.push_back(MakeModule("main"));
    PcieDriverModuleIndex index;
    index.BuildDriverModuleIndex(metadataList);

    auto result = index.ResolveLoadOrder(metadataList[0], {"main"});
    EXPECT_TRUE(result.ok);
    EXPECT_TRUE(result.loadOrder.empty());
}

HWTEST_F(PcieDriverModuleIndexTest, GetOptionsTest, TestSize.Level1)
{
    PcieDriverModprobeConfig config;
    config.moduleOptions = {{"main", "opt=v"}};
    std::vector<PcieDriverMetadata> metadataList;
    metadataList.push_back(MakeModule("main"));
    PcieDriverModuleIndex index;
    index.BuildDriverModuleIndex(metadataList, config);

    EXPECT_EQ(index.GetOptions("main"), "opt=v");
    EXPECT_EQ(index.GetOptions("unknown"), "");
}

HWTEST_F(PcieDriverModuleIndexTest, IsDenylistedTest, TestSize.Level1)
{
    PcieDriverModprobeConfig config;
    config.denylistedModules = {"blocked"};
    std::vector<PcieDriverMetadata> metadataList;
    metadataList.push_back(MakeModule("main"));
    PcieDriverModuleIndex index;
    index.BuildDriverModuleIndex(metadataList, config);

    EXPECT_TRUE(index.IsDenylisted("blocked"));
    EXPECT_FALSE(index.IsDenylisted("main"));
}

HWTEST_F(PcieDriverModuleIndexTest, IsDenylistedNormalizesNamesTest, TestSize.Level1)
{
    PcieDriverModprobeConfig config;
    config.denylistedModules = {"foo-bar"};
    std::vector<PcieDriverMetadata> metadataList;
    metadataList.push_back(MakeModule("foo_bar"));
    PcieDriverModuleIndex index;
    index.BuildDriverModuleIndex(metadataList, config);

    EXPECT_TRUE(index.IsDenylisted("foo_bar"));
}

HWTEST_F(PcieDriverModuleIndexTest, BuildAvailableModuleSnapshotTest, TestSize.Level1)
{
    std::vector<PcieDriverMetadata> metadataList;
    metadataList.push_back(MakeModule("main"));
    metadataList.push_back(MakeModule("dep"));
    PcieDriverModuleIndex index;
    index.BuildDriverModuleIndex(metadataList);

    auto snapshot = index.BuildAvailableModuleSnapshot({"main", "other"});
    ASSERT_EQ(snapshot.size(), 3u);
    EXPECT_EQ(snapshot[0], "main");
    EXPECT_EQ(snapshot[1], "other");
    EXPECT_EQ(snapshot[2], "dep");
}

} // namespace ExternalDeviceManager
} // namespace OHOS