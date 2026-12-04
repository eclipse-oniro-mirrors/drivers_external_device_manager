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

#include "bus_extension/pcie/system/security_query.h"

namespace OHOS {
namespace ExternalDeviceManager {
using namespace std;
using namespace testing::ext;

class PcieSecurityQueryTest : public testing::Test {
public:
    void SetUp() override {}
    void TearDown() override {}
};

HWTEST_F(PcieSecurityQueryTest, GetKernelVersionTest, TestSize.Level1)
{
    // Reads /proc/sys/kernel/osrelease and falls back to uname -r. On a real
    // kernel the fallback guarantees a non-empty result, but tolerate a bare host.
    std::string version = GetKernelVersion();
    EXPECT_NE(version, "");
}

HWTEST_F(PcieSecurityQueryTest, GetKabiVersionTest, TestSize.Level1)
{
    // /proc/devhost/root/build_version is only present on target kernels; the
    // function must return a string without crashing, empty on non-target hosts.
    std::string kabi = GetKabiVersion();
    SUCCEED();
}

HWTEST_F(PcieSecurityQueryTest, GetDslSafetyLevelTest, TestSize.Level1)
{
    // Defaults to "0" (denied) when the parameter is unset; "1" means allowed.
    std::string level = GetDslSafetyLevel();
    EXPECT_TRUE(level == "0" || level == "1");
}

} // namespace ExternalDeviceManager
} // namespace OHOS
