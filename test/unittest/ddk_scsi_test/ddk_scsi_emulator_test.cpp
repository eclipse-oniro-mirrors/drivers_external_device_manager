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

#include "scsi_peripheral_api.h"
#include "scsi_peripheral_types.h"
#include "gtest/gtest.h"

#ifdef ENABLE_EXTERNAL_DEVICE_DDK_SERVICE
#error "SCSI 模拟器测试需要关闭 DDK 服务编译分支"
#endif

using namespace testing::ext;

namespace OHOS {
namespace ExternalDeviceManager {

// 未启用 DDK 服务时，各接口统一报告模块不可用。
constexpr int32_t MODULE_UNAVAILABLE = SCSIPERIPHERAL_DDK_INVALID_OPERATION;

class DdkScsiEmulatorTest : public testing::Test {};

HWTEST_F(DdkScsiEmulatorTest, OH_ScsiPeripheral_Init_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_ScsiPeripheral_Init(), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkScsiEmulatorTest, OH_ScsiPeripheral_Release_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_ScsiPeripheral_Release(), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkScsiEmulatorTest, OH_ScsiPeripheral_Open_Emulator_001, TestSize.Level1)
{
    ScsiPeripheral_Device *dev = nullptr;
    EXPECT_EQ(OH_ScsiPeripheral_Open(1, 0, &dev), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkScsiEmulatorTest, OH_ScsiPeripheral_Close_Emulator_001, TestSize.Level1)
{
    ScsiPeripheral_Device *dev = nullptr;
    EXPECT_EQ(OH_ScsiPeripheral_Close(&dev), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkScsiEmulatorTest, OH_ScsiPeripheral_TestUnitReady_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_ScsiPeripheral_TestUnitReady(nullptr, nullptr, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkScsiEmulatorTest, OH_ScsiPeripheral_Inquiry_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_ScsiPeripheral_Inquiry(nullptr, nullptr, nullptr, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkScsiEmulatorTest, OH_ScsiPeripheral_ReadCapacity10_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_ScsiPeripheral_ReadCapacity10(nullptr, nullptr, nullptr, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkScsiEmulatorTest, OH_ScsiPeripheral_RequestSense_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_ScsiPeripheral_RequestSense(nullptr, nullptr, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkScsiEmulatorTest, OH_ScsiPeripheral_Read10_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_ScsiPeripheral_Read10(nullptr, nullptr, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkScsiEmulatorTest, OH_ScsiPeripheral_Write10_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_ScsiPeripheral_Write10(nullptr, nullptr, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkScsiEmulatorTest, OH_ScsiPeripheral_Verify10_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_ScsiPeripheral_Verify10(nullptr, nullptr, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkScsiEmulatorTest, OH_ScsiPeripheral_SendRequestByCdb_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_ScsiPeripheral_SendRequestByCdb(nullptr, nullptr, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkScsiEmulatorTest, OH_ScsiPeripheral_CreateDeviceMemMap_Emulator_001, TestSize.Level1)
{
    ScsiPeripheral_DeviceMemMap *devMmap = nullptr;
    EXPECT_EQ(OH_ScsiPeripheral_CreateDeviceMemMap(nullptr, 1024, &devMmap), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkScsiEmulatorTest, OH_ScsiPeripheral_DestroyDeviceMemMap_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_ScsiPeripheral_DestroyDeviceMemMap(nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkScsiEmulatorTest, OH_ScsiPeripheral_ParseBasicSenseInfo_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_ScsiPeripheral_ParseBasicSenseInfo(nullptr, 0, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkScsiEmulatorTest, OH_ScsiPeripheral_ReadCapacity16_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_ScsiPeripheral_ReadCapacity16(nullptr, nullptr, nullptr, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkScsiEmulatorTest, OH_ScsiPeripheral_Read16_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_ScsiPeripheral_Read16(nullptr, nullptr, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkScsiEmulatorTest, OH_ScsiPeripheral_Write16_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_ScsiPeripheral_Write16(nullptr, nullptr, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkScsiEmulatorTest, OH_ScsiPeripheral_Verify16_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_ScsiPeripheral_Verify16(nullptr, nullptr, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkScsiEmulatorTest, OH_ScsiPeripheral_SynchronizeCache_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_ScsiPeripheral_SynchronizeCache(nullptr, nullptr, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkScsiEmulatorTest, OH_ScsiPeripheral_Unmap_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_ScsiPeripheral_Unmap(nullptr, nullptr, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkScsiEmulatorTest, OH_ScsiPeripheral_StartStopUnit_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_ScsiPeripheral_StartStopUnit(nullptr, nullptr, nullptr), MODULE_UNAVAILABLE);
}
} // 外部设备管理命名空间结束
} // OHOS 命名空间结束
