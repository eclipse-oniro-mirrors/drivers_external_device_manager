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
#include <memory>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

#include "bus_extension/pcie/manager/pcie_driver_manager.h"
#include "bus_extension/pcie/modprobe/pcie_driver_module_index.h"

namespace OHOS {
namespace ExternalDeviceManager {

// Non-static helpers compiled from driver_ext_mgr.cpp (linked via driver_extension_manager_test).
bool ReadFile(int fileFd, std::string &content);
std::vector<std::string> SplitModprobeLine(std::string line);
void AddModuleOptions(const std::vector<std::string> &words, PcieDriverModprobeConfig &config);
void AddSoftDependencies(const std::vector<std::string> &words, PcieDriverModprobeConfig &config);
void AddModprobeConfigLine(const std::vector<std::string> &words, PcieDriverModprobeConfig &config);
void LoadModprobeFile(int directoryFd, const std::string &fileName, PcieDriverModprobeConfig &config);
PcieDriverModprobeConfig LoadModprobeConfig(const std::string &sandboxRoot);
std::shared_ptr<PcieDriverManager> BuildPcieDriverManagerDeps(const PcieDriverManagerConfig &pcieDriverConfig);

using namespace std;
using namespace testing::ext;

namespace {
class PcieTempDir {
public:
    PcieTempDir()
    {
        char tmpl[] = "/data/local/tmp/edm_modprobe_XXXXXX";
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

bool WriteFile(const std::string &path, const std::string &content)
{
    int fd = open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0) {
        return false;
    }
    ssize_t written = write(fd, content.data(), content.size());
    close(fd);
    return written == static_cast<ssize_t>(content.size());
}
} // namespace

class PcieDriverExtMgrModprobeTest : public testing::Test {
public:
    void SetUp() override {}
    void TearDown() override {}
};

HWTEST_F(PcieDriverExtMgrModprobeTest, SplitModprobeLineStripsCommentTest, TestSize.Level1)
{
    auto words = SplitModprobeLine("blacklist foo # this is a comment");
    ASSERT_EQ(words.size(), 2u);
    EXPECT_EQ(words[0], "blacklist");
    EXPECT_EQ(words[1], "foo");
}

HWTEST_F(PcieDriverExtMgrModprobeTest, SplitModprobeLineEmptyTest, TestSize.Level1)
{
    EXPECT_TRUE(SplitModprobeLine("").empty());
    EXPECT_TRUE(SplitModprobeLine("   # only comment").empty());
}

HWTEST_F(PcieDriverExtMgrModprobeTest, SplitModprobeLineWhitespaceTest, TestSize.Level1)
{
    auto words = SplitModprobeLine("  alias   pci:v*   foo  ");
    ASSERT_EQ(words.size(), 3u);
    EXPECT_EQ(words[0], "alias");
    EXPECT_EQ(words[1], "pci:v*");
    EXPECT_EQ(words[2], "foo");
}

HWTEST_F(PcieDriverExtMgrModprobeTest, AddModuleOptionsTest, TestSize.Level1)
{
    PcieDriverModprobeConfig config;
    AddModuleOptions({"options", "foo", "a", "b", "c"}, config);
    EXPECT_EQ(config.moduleOptions["foo"], "a b c");
}

HWTEST_F(PcieDriverExtMgrModprobeTest, AddModuleOptionsNoValueTest, TestSize.Level1)
{
    PcieDriverModprobeConfig config;
    AddModuleOptions({"options", "foo"}, config);
    EXPECT_EQ(config.moduleOptions["foo"], "");
}

HWTEST_F(PcieDriverExtMgrModprobeTest, AddSoftDependenciesTest, TestSize.Level1)
{
    PcieDriverModprobeConfig config;
    AddSoftDependencies({"softdep", "foo", "pre:", "bar", "baz", "post:", "qux"}, config);
    ASSERT_EQ(config.softPreDeps["foo"].size(), 2u);
    EXPECT_EQ(config.softPreDeps["foo"][0], "bar");
    EXPECT_EQ(config.softPreDeps["foo"][1], "baz");
    ASSERT_EQ(config.softPostDeps["foo"].size(), 1u);
    EXPECT_EQ(config.softPostDeps["foo"][0], "qux");
}

HWTEST_F(PcieDriverExtMgrModprobeTest, AddModprobeConfigLineEmptyTest, TestSize.Level1)
{
    PcieDriverModprobeConfig config;
    AddModprobeConfigLine({}, config);
    EXPECT_TRUE(config.denylistedModules.empty());
    EXPECT_TRUE(config.moduleOptions.empty());
}

HWTEST_F(PcieDriverExtMgrModprobeTest, AddModprobeConfigLineBlacklistTest, TestSize.Level1)
{
    PcieDriverModprobeConfig config;
    AddModprobeConfigLine({"blacklist", "foo-bar"}, config);
    EXPECT_EQ(config.denylistedModules.count("foo_bar"), 1u);
}

HWTEST_F(PcieDriverExtMgrModprobeTest, AddModprobeConfigLineAliasTest, TestSize.Level1)
{
    PcieDriverModprobeConfig config;
    AddModprobeConfigLine({"alias", "pci:v000010ECd*", "my_driver"}, config);
    ASSERT_EQ(config.aliasPatternsByModule["my_driver"].size(), 1u);
    EXPECT_EQ(config.aliasPatternsByModule["my_driver"][0], "pci:v000010ECd*");
}

HWTEST_F(PcieDriverExtMgrModprobeTest, AddModprobeConfigLineOptionsTest, TestSize.Level1)
{
    PcieDriverModprobeConfig config;
    AddModprobeConfigLine({"options", "foo", "a", "b"}, config);
    EXPECT_EQ(config.moduleOptions["foo"], "a b");
}

HWTEST_F(PcieDriverExtMgrModprobeTest, AddModprobeConfigLineSoftdepTest, TestSize.Level1)
{
    PcieDriverModprobeConfig config;
    AddModprobeConfigLine({"softdep", "foo", "pre:", "bar"}, config);
    ASSERT_EQ(config.softPreDeps["foo"].size(), 1u);
    EXPECT_EQ(config.softPreDeps["foo"][0], "bar");
}

HWTEST_F(PcieDriverExtMgrModprobeTest, AddModprobeConfigLineUnknownTest, TestSize.Level1)
{
    PcieDriverModprobeConfig config;
    AddModprobeConfigLine({"unknown", "foo"}, config);
    EXPECT_TRUE(config.denylistedModules.empty());
    EXPECT_TRUE(config.moduleOptions.empty());
    EXPECT_TRUE(config.aliasPatternsByModule.empty());
}

HWTEST_F(PcieDriverExtMgrModprobeTest, LoadModprobeConfigMissingDirectoryTest, TestSize.Level1)
{
    PcieTempDir sandbox;
    if (!sandbox.Valid()) {
        GTEST_SKIP() << "cannot create temporary directory";
    }
    auto config = LoadModprobeConfig(sandbox.Path());
    EXPECT_TRUE(config.loadSucceeded);
    EXPECT_TRUE(config.denylistedModules.empty());
}

HWTEST_F(PcieDriverExtMgrModprobeTest, LoadModprobeConfigParsesFileTest, TestSize.Level1)
{
    PcieTempDir sandbox;
    if (!sandbox.Valid()) {
        GTEST_SKIP() << "cannot create temporary directory";
    }

    std::string modprobeDir = sandbox.Path() + "/modprobe.d";
    if (mkdir(modprobeDir.c_str(), 0700) != 0) {
        GTEST_SKIP() << "cannot create modprobe.d directory";
    }

    std::string confPath = modprobeDir + "/drivers.conf";
    std::string confContent =
        "# comment line\n"
        "blacklist blocked_mod\n"
        "alias pci:v000010ECd* my_driver\n"
        "options my_driver opt1 opt2\n"
        "softdep my_driver pre: dep1 dep2\n";
    if (!WriteFile(confPath, confContent)) {
        GTEST_SKIP() << "cannot write modprobe config";
    }

    auto config = LoadModprobeConfig(sandbox.Path());
    EXPECT_TRUE(config.loadSucceeded);
    EXPECT_EQ(config.denylistedModules.count("blocked_mod"), 1u);
    ASSERT_EQ(config.aliasPatternsByModule["my_driver"].size(), 1u);
    EXPECT_EQ(config.aliasPatternsByModule["my_driver"][0], "pci:v000010ECd*");
    EXPECT_EQ(config.moduleOptions["my_driver"], "opt1 opt2");
    ASSERT_EQ(config.softPreDeps["my_driver"].size(), 2u);
    EXPECT_EQ(config.softPreDeps["my_driver"][0], "dep1");
    EXPECT_EQ(config.softPreDeps["my_driver"][1], "dep2");

    unlink(confPath.c_str());
    rmdir(modprobeDir.c_str());
}

HWTEST_F(PcieDriverExtMgrModprobeTest, ReadFileTest, TestSize.Level1)
{
    PcieTempDir sandbox;
    if (!sandbox.Valid()) {
        GTEST_SKIP() << "cannot create temporary directory";
    }

    std::string filePath = sandbox.Path() + "/sample.conf";
    if (!WriteFile(filePath, "hello pcie")) {
        GTEST_SKIP() << "cannot write sample file";
    }

    int fd = open(filePath.c_str(), O_RDONLY);
    ASSERT_GE(fd, 0);
    std::string content;
    EXPECT_TRUE(ReadFile(fd, content));
    EXPECT_EQ(content, "hello pcie");
    close(fd);
    unlink(filePath.c_str());
}

HWTEST_F(PcieDriverExtMgrModprobeTest, BuildPcieDriverManagerDepsTest, TestSize.Level1)
{
    PcieDriverManagerConfig config;
    config.sandboxRoot = "/tmp";
    auto manager = BuildPcieDriverManagerDeps(config);
    EXPECT_NE(manager, nullptr);
}

} // namespace ExternalDeviceManager
} // namespace OHOS
