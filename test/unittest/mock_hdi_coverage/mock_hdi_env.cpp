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

#include "mock_hdi_env.h"

#include "edm_errors.h"
#include "hilog_wrapper.h"

namespace OHOS {
namespace ExternalDeviceManager {

bool MockHdiEnv::HasRealSaEnvironment()
{
    sptr<ISystemAbilityManager> sam = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    if (sam == nullptr) {
        return false;
    }
    return sam->CheckSystemAbility(HDF_EXTERNAL_DEVICE_MANAGER_SA_ID) != nullptr;
}

int32_t MockHdiEnv::TryRegisterMockSa(const sptr<IRemoteObject> &mockService)
{
    sptr<ISystemAbilityManager> sam = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    if (sam == nullptr) {
        EDM_LOGE(MODULE_FRAMEWORK, "get samgr failed");
        return UsbErrCode::EDM_ERR_GET_SYSTEM_ABILITY_MANAGER_FAILED;
    }
    return sam->AddSystemAbility(HDF_EXTERNAL_DEVICE_MANAGER_SA_ID, mockService);
}

void MockHdiEnv::UnregisterMockSa()
{
    sptr<ISystemAbilityManager> sam = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    if (sam == nullptr) {
        return;
    }
    sam->RemoveSystemAbility(HDF_EXTERNAL_DEVICE_MANAGER_SA_ID);
}

} // namespace ExternalDeviceManager
} // namespace OHOS
