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
#include "safe_mode_checker.h"

namespace OHOS {
namespace ExternalDeviceManager {
using namespace testing::ext;

class SafeModeCheckerTest : public testing::Test {
public:
    void SetUp() override
    {
        SafeModeChecker::ClearBootModeValueForTest();
    }
    void TearDown() override
    {
        SafeModeChecker::ClearBootModeValueForTest();
    }
};

/*
 * Feature: safe mode detection
 * Function: SafeModeChecker::IsSafeMode
 * Case: boot mode value equals safe_mode
 */
HWTEST_F(SafeModeCheckerTest, IsSafeModeExactMatch, TestSize.Level1)
{
    SafeModeChecker::SetBootModeValueForTest(SafeModeChecker::SAFE_MODE_PARAM_VALUE);
    EXPECT_TRUE(SafeModeChecker::IsSafeMode());
}

/*
 * Feature: safe mode detection
 * Function: SafeModeChecker::IsSafeMode
 * Case: boot mode parameter is empty
 */
HWTEST_F(SafeModeCheckerTest, EmptyValueIsNotSafeMode, TestSize.Level1)
{
    SafeModeChecker::SetBootModeValueForTest("");
    EXPECT_FALSE(SafeModeChecker::IsSafeMode());
}

/*
 * Feature: safe mode detection
 * Function: SafeModeChecker::IsSafeMode
 * Case: boot mode value is another mode
 */
HWTEST_F(SafeModeCheckerTest, OtherBootModeIsNotSafeMode, TestSize.Level1)
{
    SafeModeChecker::SetBootModeValueForTest("charger");
    EXPECT_FALSE(SafeModeChecker::IsSafeMode());
}

/*
 * Feature: safe mode detection
 * Function: SafeModeChecker::IsSafeMode
 * Case: boot mode value differs only by letter case
 */
HWTEST_F(SafeModeCheckerTest, UpperCaseIsNotSafeMode, TestSize.Level1)
{
    SafeModeChecker::SetBootModeValueForTest("SAFE_MODE");
    EXPECT_FALSE(SafeModeChecker::IsSafeMode());
}

/*
 * Feature: safe mode detection
 * Function: SafeModeChecker::IsSafeMode
 * Case: boot mode value misses the underscore
 */
HWTEST_F(SafeModeCheckerTest, NoUnderscoreIsNotSafeMode, TestSize.Level1)
{
    SafeModeChecker::SetBootModeValueForTest("safemode");
    EXPECT_FALSE(SafeModeChecker::IsSafeMode());
}

/*
 * Feature: safe mode detection
 * Function: SafeModeChecker::IsSafeMode
 * Case: boot mode value has trailing space
 */
HWTEST_F(SafeModeCheckerTest, TrailingSpaceIsNotSafeMode, TestSize.Level1)
{
    SafeModeChecker::SetBootModeValueForTest("safe_mode ");
    EXPECT_FALSE(SafeModeChecker::IsSafeMode());
}
} // namespace ExternalDeviceManager
} // namespace OHOS
