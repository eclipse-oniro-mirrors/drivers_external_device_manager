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

#include "bus_extension/pcie/common/pcie_wildcard_match.h"

namespace OHOS {
namespace ExternalDeviceManager {
using namespace std;
using namespace testing::ext;

class PcieWildcardMatchTest : public testing::Test {
public:
    void SetUp() override {}
    void TearDown() override {}
};

HWTEST_F(PcieWildcardMatchTest, ExactMatchTest, TestSize.Level1)
{
    EXPECT_TRUE(PcieWildcardMatch("abc", "abc"));
}

HWTEST_F(PcieWildcardMatchTest, QuestionMarkMatchesSingleCharTest, TestSize.Level1)
{
    EXPECT_TRUE(PcieWildcardMatch("a?c", "abc"));
    EXPECT_TRUE(PcieWildcardMatch("?bc", "abc"));
}

HWTEST_F(PcieWildcardMatchTest, StarMatchesAnySequenceTest, TestSize.Level1)
{
    EXPECT_TRUE(PcieWildcardMatch("a*c", "abc"));
    EXPECT_TRUE(PcieWildcardMatch("a*c", "abbbc"));
    EXPECT_TRUE(PcieWildcardMatch("a*c", "ac"));
}

HWTEST_F(PcieWildcardMatchTest, StarOnlyPatternTest, TestSize.Level1)
{
    EXPECT_TRUE(PcieWildcardMatch("*", ""));
    EXPECT_TRUE(PcieWildcardMatch("*", "anything"));
}

HWTEST_F(PcieWildcardMatchTest, MismatchTest, TestSize.Level1)
{
    EXPECT_FALSE(PcieWildcardMatch("abc", "abd"));
    EXPECT_FALSE(PcieWildcardMatch("abc", "ab"));
    EXPECT_FALSE(PcieWildcardMatch("a?c", "ac"));
}

HWTEST_F(PcieWildcardMatchTest, EmptyPatternTest, TestSize.Level1)
{
    EXPECT_TRUE(PcieWildcardMatch("", ""));
    EXPECT_FALSE(PcieWildcardMatch("", "a"));
    EXPECT_FALSE(PcieWildcardMatch("a", ""));
}

HWTEST_F(PcieWildcardMatchTest, TrailingStarTest, TestSize.Level1)
{
    EXPECT_TRUE(PcieWildcardMatch("pci:v000010ECd00008168*", "pci:v000010ECd00008168sv00000001sd00000001bc02sc00i00"));
}

} // namespace ExternalDeviceManager
} // namespace OHOS
