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

#ifndef EXT_DEV_MGR_MOCK_HDI_ENV_H
#define EXT_DEV_MGR_MOCK_HDI_ENV_H

#include "if_system_ability_manager.h"
#include "iservice_registry.h"
#include "iremote_object.h"
#include "system_ability_definition.h"

namespace OHOS {
namespace ExternalDeviceManager {

class MockHdiEnv {
public:
    MockHdiEnv() = default;
    ~MockHdiEnv() = default;
    static bool HasRealSaEnvironment();
    static int32_t TryRegisterMockSa(const sptr<IRemoteObject> &mockService);
    static void UnregisterMockSa();
};

} // namespace ExternalDeviceManager
} // namespace OHOS

#endif // EXT_DEV_MGR_MOCK_HDI_ENV_H
