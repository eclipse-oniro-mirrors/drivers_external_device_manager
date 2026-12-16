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

#include "audio_ddk_api.h"
#include <gtest/gtest.h>

using namespace testing::ext;

namespace {
class DdkAudioEmulatorTest : public testing::Test {};
} // namespace

HWTEST_F(DdkAudioEmulatorTest, OH_Audio_Init_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Audio_Init(), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_Audio_Release_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Audio_Release(), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_Audio_Open_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Audio_Open(0, 0, nullptr), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_Audio_Close_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Audio_Close(nullptr), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_Audio_StartPlay_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Audio_StartPlay(nullptr), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_Audio_StopPlay_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Audio_StopPlay(nullptr), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_Audio_StartCapture_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Audio_StartCapture(nullptr, nullptr, nullptr), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_Audio_StopCapture_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Audio_StopCapture(nullptr), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_Audio_Write_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Audio_Write(nullptr, nullptr, 0, nullptr), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_Audio_Read_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Audio_Read(nullptr, nullptr, 0, nullptr, nullptr), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_Audio_SetVolume_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Audio_SetVolume(nullptr, 0, 0, 0), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_Audio_GetVolume_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Audio_GetVolume(nullptr, 0, 0, nullptr), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_Audio_SetMute_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Audio_SetMute(nullptr, 0, 0, false), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_Audio_GetMute_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Audio_GetMute(nullptr, 0, 0, nullptr), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_Audio_GetVolumeRange_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Audio_GetVolumeRange(nullptr, 0, 0, nullptr), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_Audio_GetControlCapabilities_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Audio_GetControlCapabilities(nullptr, 0, 0, nullptr), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_Audio_Drain_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Audio_Drain(nullptr, 0), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_Audio_Flush_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Audio_Flush(nullptr, 0), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_Audio_SendVendorRequest_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Audio_SendVendorRequest(nullptr, 0, 0, 0, 0, nullptr, 0, nullptr), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_Audio_GetConfigParamsList_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Audio_GetConfigParamsList(nullptr, nullptr), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_Audio_SetConfigParams_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Audio_SetConfigParams(nullptr, nullptr), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_Audio_GetClockSources_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Audio_GetClockSources(nullptr, nullptr), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_Audio_SetClockSource_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_Audio_SetClockSource(nullptr, 0), AUDIO_DDK_INVALID_OPERATION);
}
