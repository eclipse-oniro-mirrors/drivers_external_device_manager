/*
 * Copyright (C) 2026 HiHope Open Source Organization .
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "blockstorage_ddk_api.h"
#include <gtest/gtest.h>

using namespace testing::ext;

namespace {
class DdkBlockStorageEmulatorTest : public testing::Test {};
constexpr int32_t MODULE_UNAVAILABLE = OH_BLOCKSTORAGE_DDK_NOT_SUPPORTED;
} // namespace

HWTEST_F(DdkBlockStorageEmulatorTest, OH_BlockStorage_Init_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_BlockStorage_Init(), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkBlockStorageEmulatorTest, OH_BlockStorage_Release_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_BlockStorage_Release(), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkBlockStorageEmulatorTest, OH_BlockStorage_Open_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_BlockStorage_Open(0, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkBlockStorageEmulatorTest, OH_BlockStorage_Close_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_BlockStorage_Close(nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkBlockStorageEmulatorTest, OH_BlockStorage_GetDeviceInfo_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_BlockStorage_GetDeviceInfo(nullptr, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkBlockStorageEmulatorTest, OH_BlockStorage_ReadCapacity_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_BlockStorage_ReadCapacity(nullptr, nullptr, nullptr, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkBlockStorageEmulatorTest, OH_BlockStorage_Read_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_BlockStorage_Read(nullptr, 0, 0, nullptr, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkBlockStorageEmulatorTest, OH_BlockStorage_Write_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_BlockStorage_Write(nullptr, 0, 0, nullptr, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkBlockStorageEmulatorTest, OH_BlockStorage_Sync_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_BlockStorage_Sync(nullptr, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkBlockStorageEmulatorTest, OH_BlockStorage_Discard_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_BlockStorage_Discard(nullptr, 0, 0, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkBlockStorageEmulatorTest, OH_BlockStorage_SetCryptoVendorCallback_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_BlockStorage_SetCryptoVendorCallback(nullptr, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkBlockStorageEmulatorTest, OH_BlockStorage_CreateDeviceMemMap_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_BlockStorage_CreateDeviceMemMap(nullptr, 0, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkBlockStorageEmulatorTest, OH_BlockStorage_DestroyDeviceMemMap_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_BlockStorage_DestroyDeviceMemMap(nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkBlockStorageEmulatorTest, OH_BlockStorage_SendSecurityCommand_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_BlockStorage_SendSecurityCommand(nullptr, false, 0, 0, false, nullptr, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkBlockStorageEmulatorTest, OH_BlockStorage_GetLastError_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_BlockStorage_GetLastError(nullptr, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkBlockStorageEmulatorTest, OH_BlockStorage_Eject_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_BlockStorage_Eject(nullptr, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkBlockStorageEmulatorTest, OH_BlockStorage_StartStopUnit_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_BlockStorage_StartStopUnit(nullptr, nullptr, nullptr), MODULE_UNAVAILABLE);
}
