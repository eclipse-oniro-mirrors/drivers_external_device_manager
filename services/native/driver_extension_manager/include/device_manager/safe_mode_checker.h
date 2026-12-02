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

#ifndef OHOS_EXTERNAL_DEVICE_MANAGER_SAFE_MODE_CHECKER_H
#define OHOS_EXTERNAL_DEVICE_MANAGER_SAFE_MODE_CHECKER_H

#include <string>

namespace OHOS {
namespace ExternalDeviceManager {
class SafeModeChecker {
public:
    /**
     * @brief Whether the system booted in safe mode. The value of the system parameter
     *        ohos.boot.mode must be exactly "safe_mode". A missing parameter, a read
     *        failure or any other value is treated as normal mode.
     */
    static bool IsSafeMode();

    /**
     * @brief Current value of the system parameter ohos.boot.mode, empty when unavailable.
     */
    static std::string GetBootModeValue();

    /**
     * @brief Test only hook that overrides the boot mode value read from the system parameter.
     *        Production code never calls it.
     */
    static void SetBootModeValueForTest(const std::string &value);

    /**
     * @brief Test only hook that restores reading the real system parameter.
     */
    static void ClearBootModeValueForTest();

    static constexpr const char *SAFE_MODE_PARAM_KEY = "ohos.boot.mode";
    static constexpr const char *SAFE_MODE_PARAM_VALUE = "safe_mode";
};
} // namespace ExternalDeviceManager
} // namespace OHOS
#endif // OHOS_EXTERNAL_DEVICE_MANAGER_SAFE_MODE_CHECKER_H
