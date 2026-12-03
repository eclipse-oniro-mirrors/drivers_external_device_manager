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

#include "accesstoken_kit.h"
#include "nativetoken_kit.h"
#include "token_setproc.h"

#include "edm_errors.h"
#include "ext_permission_manager.h"
#include "hilog_wrapper.h"

namespace OHOS {
namespace ExternalDeviceManager {
using namespace testing::ext;
using namespace OHOS::Security::AccessToken;

namespace {
constexpr const char *PERM_BIND = "ohos.permission.ACCESS_EXTENSIONAL_DEVICE_DRIVER";
constexpr const char *PERM_DDK = "ohos.permission.ACCESS_DDK_DRIVERS";

// switch the current process token with the given permission set
uint64_t SetNativeToken(const char **perms, int permsNum, const char *apl)
{
    NativeTokenInfoParams infoInstance = {
        .dcapsNum = 0,
        .permsNum = permsNum,
        .aclsNum = 0,
        .dcaps = nullptr,
        .perms = perms,
        .acls = nullptr,
        .aplStr = apl,
    };
    infoInstance.processName = "ExtPermissionMockTest";
    uint64_t tokenId = GetAccessTokenId(&infoInstance);
    SetSelfTokenID(tokenId);
    AccessTokenKit::ReloadNativeTokenInfo();
    return tokenId;
}
} // namespace

class ExtPermissionManagerTest : public testing::Test {
public:
    void SetUp() override
    {
        // default: native token without any permission
        SetNativeToken(nullptr, 0, "system_core");
    }
};

HWTEST_F(ExtPermissionManagerTest, VerifyPermissionGranted001, TestSize.Level1)
{
    const char *perms[] = {PERM_BIND};
    SetNativeToken(perms, 1, "system_core");
    EXPECT_TRUE(ExtPermissionManager::VerifyPermission(PERM_BIND));
}

HWTEST_F(ExtPermissionManagerTest, VerifyPermissionGranted002, TestSize.Level1)
{
    const char *perms[] = {PERM_BIND, PERM_DDK};
    SetNativeToken(perms, 2, "system_basic");
    EXPECT_TRUE(ExtPermissionManager::VerifyPermission(PERM_DDK));
}

HWTEST_F(ExtPermissionManagerTest, VerifyPermissionDenied001, TestSize.Level1)
{
    // token carries no permission at all
    EXPECT_FALSE(ExtPermissionManager::VerifyPermission(PERM_BIND));
}

HWTEST_F(ExtPermissionManagerTest, VerifyPermissionDenied002, TestSize.Level1)
{
    const char *perms[] = {PERM_DDK};
    SetNativeToken(perms, 1, "system_core");
    EXPECT_FALSE(ExtPermissionManager::VerifyPermission(PERM_BIND));
}

HWTEST_F(ExtPermissionManagerTest, VerifyPermissionUnknown002, TestSize.Level1)
{
    const char *perms[] = {PERM_BIND};
    SetNativeToken(perms, 1, "system_core");
    EXPECT_FALSE(ExtPermissionManager::VerifyPermission("ohos.permission.NO_SUCH_PERMISSION"));
}

HWTEST_F(ExtPermissionManagerTest, IsSystemAppOrSaNative001, TestSize.Level1)
{
    EXPECT_TRUE(ExtPermissionManager::IsSystemAppOrSa());
}

HWTEST_F(ExtPermissionManagerTest, IsSystemAppOrSaInvalidToken001, TestSize.Level1)
{
    SetSelfTokenID(0);
    EXPECT_FALSE(ExtPermissionManager::IsSystemAppOrSa());
}

HWTEST_F(ExtPermissionManagerTest, GetCallingTokenID001, TestSize.Level1)
{
    const char *perms[] = {PERM_BIND};
    uint64_t tokenId = SetNativeToken(perms, 1, "system_core");
    EXPECT_EQ(static_cast<uint64_t>(ExtPermissionManager::GetCallingTokenID()), tokenId);
}

HWTEST_F(ExtPermissionManagerTest, GetPermissionValuesNoAppIds001, TestSize.Level1)
{
    std::unordered_set<std::string> values;
    EXPECT_FALSE(ExtPermissionManager::GetPermissionValues(PERM_DDK, values));
    EXPECT_TRUE(values.empty());
}

HWTEST_F(ExtPermissionManagerTest, GetPermissionValuesUnknownPerm001, TestSize.Level1)
{
    std::unordered_set<std::string> values;
    EXPECT_FALSE(ExtPermissionManager::GetPermissionValues("ohos.permission.NO_SUCH_PERMISSION", values));
    EXPECT_TRUE(values.empty());
}

HWTEST_F(ExtPermissionManagerTest, GetHapTokenInfoNativeToken001, TestSize.Level1)
{
    const char *perms[] = {PERM_BIND};
    uint64_t tokenId = SetNativeToken(perms, 1, "system_core");
    HapTokenInfo hapInfo;
    EXPECT_FALSE(ExtPermissionManager::GetHapTokenInfo(static_cast<uint32_t>(tokenId), hapInfo));
}

HWTEST_F(ExtPermissionManagerTest, GetHapTokenInfoInvalidToken001, TestSize.Level1)
{
    HapTokenInfo hapInfo;
    EXPECT_FALSE(ExtPermissionManager::GetHapTokenInfo(0, hapInfo));
    EXPECT_FALSE(ExtPermissionManager::GetHapTokenInfo(0xFFFFFFFF, hapInfo));
}
} // namespace ExternalDeviceManager
} // namespace OHOS
