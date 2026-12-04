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

#include "bus_extension/pcie/common/pcie_driver_types.h"

namespace OHOS {
namespace ExternalDeviceManager {
using namespace std;
using namespace testing::ext;

class PcieDriverTypesTest : public testing::Test {
public:
    void SetUp() override {}
    void TearDown() override {}
};

HWTEST_F(PcieDriverTypesTest, NormalizePcieModuleNameReplacesHyphensTest, TestSize.Level1)
{
    EXPECT_EQ(NormalizePcieModuleName("foo-bar"), "foo_bar");
    EXPECT_EQ(NormalizePcieModuleName("a-b-c"), "a_b_c");
}

HWTEST_F(PcieDriverTypesTest, NormalizePcieModuleNameNoChangeTest, TestSize.Level1)
{
    EXPECT_EQ(NormalizePcieModuleName("foo_bar"), "foo_bar");
    EXPECT_EQ(NormalizePcieModuleName("foo"), "foo");
    EXPECT_EQ(NormalizePcieModuleName(""), "");
}

HWTEST_F(PcieDriverTypesTest, FailureReasonToStringTest, TestSize.Level1)
{
    EXPECT_STREQ(PcieDriverFailureReasonToString(PcieDriverFailureReason::NONE), "NONE");
    EXPECT_STREQ(PcieDriverFailureReasonToString(PcieDriverFailureReason::INVALID_RECORD), "INVALID_RECORD");
    EXPECT_STREQ(PcieDriverFailureReasonToString(PcieDriverFailureReason::LOAD_FAILED), "LOAD_FAILED");
    EXPECT_STREQ(PcieDriverFailureReasonToString(static_cast<PcieDriverFailureReason>(999)), "UNKNOWN");
}

HWTEST_F(PcieDriverTypesTest, LoadStatusToStringTest, TestSize.Level1)
{
    EXPECT_STREQ(PcieDriverLoadStatusToString(PcieDriverLoadStatus::LOADED), "LOADED");
    EXPECT_STREQ(PcieDriverLoadStatusToString(PcieDriverLoadStatus::SA_PATH_ESCAPE), "SA_PATH_ESCAPE");
    EXPECT_STREQ(PcieDriverLoadStatusToString(static_cast<PcieDriverLoadStatus>(999)), "UNKNOWN");
}

} // namespace ExternalDeviceManager
} // namespace OHOS
