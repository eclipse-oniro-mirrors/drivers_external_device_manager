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

HWTEST_F(DdkAudioEmulatorTest, OH_AudioDdk_Init_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_Init(), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_AudioDdk_Release_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_Release(), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_AudioDdk_Open_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_Open(0, 0, nullptr), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_AudioDdk_Close_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_Close(nullptr), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_AudioDdk_StartPlay_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_StartPlay(nullptr), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_AudioDdk_StopPlay_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_StopPlay(nullptr), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_AudioDdk_StartCapture_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_StartCapture(nullptr, nullptr, nullptr), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_AudioDdk_StopCapture_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_StopCapture(nullptr), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_AudioDdk_Write_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_Write(nullptr, nullptr, 0, nullptr), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_AudioDdk_Read_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_Read(nullptr, nullptr, 0, nullptr, nullptr), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_AudioDdk_SetVolume_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_SetVolume(nullptr, 0, 0, 0), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_AudioDdk_GetVolume_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_GetVolume(nullptr, 0, 0, nullptr), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_AudioDdk_SetMute_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_SetMute(nullptr, 0, 0, false), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_AudioDdk_GetMute_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_GetMute(nullptr, 0, 0, nullptr), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_AudioDdk_GetVolumeRange_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_GetVolumeRange(nullptr, 0, 0, nullptr), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_AudioDdk_GetControlCapabilities_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_GetControlCapabilities(nullptr, 0, 0, nullptr), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_AudioDdk_Drain_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_Drain(nullptr, 0), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_AudioDdk_Flush_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_Flush(nullptr, 0), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_AudioDdk_SendVendorRequest_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_SendVendorRequest(nullptr, 0, 0, 0, 0, nullptr, 0, nullptr), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_AudioDdk_GetConfigParamsList_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_GetConfigParamsList(nullptr, nullptr, nullptr), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_AudioDdk_SetConfigParams_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_SetConfigParams(nullptr, nullptr), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_AudioDdk_GetClockSources_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_GetClockSources(nullptr, nullptr, nullptr), AUDIO_DDK_INVALID_OPERATION);
}

HWTEST_F(DdkAudioEmulatorTest, OH_AudioDdk_SetClockSource_Emulator_001, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_SetClockSource(nullptr, 0), AUDIO_DDK_INVALID_OPERATION);
}
