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

#include "network_ddk_api.h"
#include <gtest/gtest.h>

using namespace testing::ext;

namespace {
class DdkNetworkEmulatorTest : public testing::Test {};
constexpr int32_t MODULE_UNAVAILABLE = OH_NETWORK_DDK_INVALID_OPERATION;
} // namespace

HWTEST_F(DdkNetworkEmulatorTest, OH_Network_Init_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Network_Init(), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkNetworkEmulatorTest, OH_Network_Release_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Network_Release(), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkNetworkEmulatorTest, OH_Network_Open_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Network_Open(0, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkNetworkEmulatorTest, OH_Network_Close_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Network_Close(nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkNetworkEmulatorTest, OH_Network_Start_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Network_Start(nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkNetworkEmulatorTest, OH_Network_Stop_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Network_Stop(nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkNetworkEmulatorTest, OH_Network_GetProtocol_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Network_GetProtocol(nullptr, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkNetworkEmulatorTest, OH_Network_GetDeviceInfo_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Network_GetDeviceInfo(nullptr, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkNetworkEmulatorTest, OH_Network_GetCapabilities_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Network_GetCapabilities(nullptr, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkNetworkEmulatorTest, OH_Network_GetMacAddr_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Network_GetMacAddr(nullptr, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkNetworkEmulatorTest, OH_Network_SetMacAddr_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Network_SetMacAddr(nullptr, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkNetworkEmulatorTest, OH_Network_GetMtu_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Network_GetMtu(nullptr, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkNetworkEmulatorTest, OH_Network_GetLinkState_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Network_GetLinkState(nullptr, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkNetworkEmulatorTest, OH_Network_RegisterLinkCallback_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Network_RegisterLinkCallback(nullptr, nullptr, nullptr, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkNetworkEmulatorTest, OH_Network_SetPacketFilter_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Network_SetPacketFilter(nullptr, 0), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkNetworkEmulatorTest, OH_Network_SetMulticastFilter_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Network_SetMulticastFilter(nullptr, nullptr, 0), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkNetworkEmulatorTest, OH_Network_SetTxTerminationMode_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Network_SetTxTerminationMode(nullptr, NETWORK_TX_TERMINATION_PADDING), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkNetworkEmulatorTest, OH_Network_Send_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Network_Send(nullptr, nullptr, 0, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkNetworkEmulatorTest, OH_Network_RegisterRxCallback_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Network_RegisterRxCallback(nullptr, nullptr, nullptr, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkNetworkEmulatorTest, OH_Network_GetStats_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Network_GetStats(nullptr, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkNetworkEmulatorTest, OH_Network_GetLastError_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Network_GetLastError(nullptr, nullptr), MODULE_UNAVAILABLE);
}

HWTEST_F(DdkNetworkEmulatorTest, OH_Network_SendVendorRequest_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Network_SendVendorRequest(nullptr, 0, 0, 0, 0, nullptr, 0, nullptr), MODULE_UNAVAILABLE);
}

// 调用者提供输出空间时，未启用的接口保持原有内容。
HWTEST_F(DdkNetworkEmulatorTest, UnavailablePreservesOutputs, TestSize.Level1)
{
    uint32_t mtu = 1500;
    uint32_t sent = 42;
    uint8_t frame[60] = {};
    EXPECT_EQ(OH_Network_GetMtu(nullptr, &mtu), MODULE_UNAVAILABLE);
    EXPECT_EQ(mtu, 1500u);
    EXPECT_EQ(OH_Network_Send(nullptr, frame, sizeof(frame), &sent), MODULE_UNAVAILABLE);
    EXPECT_EQ(sent, 42u);
}
