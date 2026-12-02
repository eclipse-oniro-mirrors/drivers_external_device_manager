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

#include "safe_mode_checker.h"

#include "hilog_wrapper.h"
#include "parameters.h"

namespace OHOS {
namespace ExternalDeviceManager {
namespace {
std::string g_bootModeTestValue;
bool g_useTestValue = false;
} // namespace

std::string SafeModeChecker::GetBootModeValue()
{
    if (g_useTestValue) {
        return g_bootModeTestValue;
    }
    return OHOS::system::GetParameter(SAFE_MODE_PARAM_KEY, "");
}

bool SafeModeChecker::IsSafeMode()
{
    bool isSafeMode = (GetBootModeValue() == SAFE_MODE_PARAM_VALUE);
    if (isSafeMode) {
        EDM_LOGI(MODULE_DEV_MGR, "system booted in safe mode");
    }
    return isSafeMode;
}

void SafeModeChecker::SetBootModeValueForTest(const std::string &value)
{
    g_bootModeTestValue = value;
    g_useTestValue = true;
}

void SafeModeChecker::ClearBootModeValueForTest()
{
    g_bootModeTestValue.clear();
    g_useTestValue = false;
}
} // namespace ExternalDeviceManager
} // namespace OHOS
