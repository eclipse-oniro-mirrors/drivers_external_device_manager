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

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <future>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <vector>

#include "audio_ddk_api.h"
#include "audio_ddk_types.h"
#include "v1_0/iaudio_ddk.h"

// 仅使下一次显式 nothrow 分配失败，普通分配继续使用运行库。
namespace {
thread_local bool g_failNextNothrowAllocation = false;
}
void* operator new(std::size_t size, const std::nothrow_t&) noexcept
{
    if (g_failNextNothrowAllocation) {
        g_failNextNothrowAllocation = false;
        return nullptr;
    }
    try {
        return ::operator new(size);
    } catch (...) {
        return nullptr;
    }
}

using namespace testing::ext;
using testing::_;
using testing::Return;
namespace Hdi = OHOS::HDI::Usb::AudioDdk::V1_0;

// 独立测试目标直接编译真实客户端实现，以验证连接与死亡监听内部状态；本目标不链接 audio 动态库。
#include <pthread.h>
#include <cerrno>
namespace {
thread_local int g_threadCreateError = 0;
int TestThreadCreate(pthread_t* thread, const pthread_attr_t* attributes,
    void* (*entry)(void*), void* context)
{
    if (g_threadCreateError != 0) {
        return g_threadCreateError;
    }
    return pthread_create(thread, attributes, entry, context);
}
}
#define pthread_create TestThreadCreate
#include "audio_ddk_api.cpp"
#undef pthread_create
#include "ipc_object_stub.h"
void SetDdk(OHOS::sptr<Hdi::IAudioDdk>& ddk);
Audio_Device* NewAudioDevice();
void DeleteAudioDevice(Audio_Device** dev);

namespace {

// 按接口声明模拟 HDI 服务，检查 C API 发起的调用及结果交付。
class MockAudioDdk : public Hdi::IAudioDdk {
public:
    MOCK_METHOD(int32_t, Init, (), (override));
    MOCK_METHOD(int32_t, Release, (), (override));
    MOCK_METHOD(int32_t, Open, (uint64_t deviceId, uint8_t interfaceIndex, Hdi::AudioDdkDevice& dev), (override));
    MOCK_METHOD(int32_t, Close, (const Hdi::AudioDdkDevice& dev), (override));
    MOCK_METHOD(int32_t, StartPlay, (const Hdi::AudioDdkDevice& dev), (override));
    MOCK_METHOD(int32_t, StopPlay, (const Hdi::AudioDdkDevice& dev), (override));
    MOCK_METHOD(int32_t, ReadCaptureWait,
        (const Hdi::AudioDdkDevice&, uint32_t, bool, uint64_t, std::vector<uint8_t>&, bool&, uint32_t&, uint64_t&),
        (override));
    MOCK_METHOD(int32_t, StartCaptureRead, (const Hdi::AudioDdkDevice& dev), (override));
    MOCK_METHOD(int32_t, StopCapture, (const Hdi::AudioDdkDevice& dev), (override));
    MOCK_METHOD(int32_t, Drain, (const Hdi::AudioDdkDevice& dev, uint8_t direction), (override));
    MOCK_METHOD(int32_t, Flush, (const Hdi::AudioDdkDevice& dev, uint8_t direction), (override));
    MOCK_METHOD(int32_t, Write,
        (const Hdi::AudioDdkDevice& dev, const std::vector<uint8_t>& data, uint32_t len, int32_t& written), (override));
    MOCK_METHOD(int32_t, Read,
        (const Hdi::AudioDdkDevice& dev, std::vector<uint8_t>& data, uint32_t len, int32_t& read, bool& overflow),
        (override));
    MOCK_METHOD(int32_t, SetVolume,
        (const Hdi::AudioDdkDevice& dev, uint8_t direction, uint8_t channel, int16_t volume), (override));
    MOCK_METHOD(int32_t, GetVolume,
        (const Hdi::AudioDdkDevice& dev, uint8_t direction, uint8_t channel, int16_t& volume), (override));
    MOCK_METHOD(
        int32_t, SetMute, (const Hdi::AudioDdkDevice& dev, uint8_t direction, uint8_t channel, bool mute), (override));
    MOCK_METHOD(
        int32_t, GetMute, (const Hdi::AudioDdkDevice& dev, uint8_t direction, uint8_t channel, bool& mute), (override));
    MOCK_METHOD(int32_t, GetVolumeRange,
        (const Hdi::AudioDdkDevice& dev, uint8_t direction, uint8_t channel, Hdi::AudioVolumeRange& range), (override));
    MOCK_METHOD(int32_t, GetControlCapabilities,
        (const Hdi::AudioDdkDevice& dev, uint8_t direction, uint8_t channel, Hdi::AudioControlCapabilities& caps),
        (override));
    MOCK_METHOD(int32_t, SendVendorRequest,
        (const Hdi::AudioDdkDevice& dev, uint8_t type, uint8_t request, uint16_t value, uint16_t index,
            const std::vector<uint8_t>& data, uint32_t len, std::vector<uint8_t>& rxData, uint32_t& transferred),
        (override));
    MOCK_METHOD(
        int32_t, GetParams, (const Hdi::AudioDdkDevice& dev, std::vector<Hdi::AudioParamsInfo>& params), (override));
    MOCK_METHOD(int32_t, SetParams, (const Hdi::AudioDdkDevice& dev, const Hdi::AudioParamsInfo& params), (override));
    MOCK_METHOD(int32_t, GetClockSources,
        (const Hdi::AudioDdkDevice& dev, std::vector<Hdi::AudioClockSourceInfo>& sources), (override));
    MOCK_METHOD(int32_t, SetClockSource, (const Hdi::AudioDdkDevice& dev, uint8_t clockId), (override));
};

std::vector<uint8_t> g_captureData;
bool g_captureOverflow = false;
int32_t g_captureError = 0;

void CaptureData(const uint8_t* data, uint32_t length, bool overflow)
{
    g_captureData.assign(data, data + length);
    g_captureOverflow = overflow;
}

void CaptureError(int32_t error) { g_captureError = error; }

class AudioDdkTest : public testing::Test {
protected:
    void SetUp() override
    {
        mockDdk_ = new testing::StrictMock<MockAudioDdk>();
        OHOS::sptr<Hdi::IAudioDdk> ddk = mockDdk_;
        SetDdk(ddk);
        dev_ = NewAudioDevice();
        ASSERT_NE(dev_, nullptr);
        g_captureData.clear();
        g_captureOverflow = false;
        g_captureError = 0;
    }

    void TearDown() override
    {
        DeleteAudioDevice(&dev_);
        OHOS::sptr<Hdi::IAudioDdk> ddk;
        SetDdk(ddk);
        mockDdk_ = nullptr;
    }

    OHOS::sptr<testing::StrictMock<MockAudioDdk>> mockDdk_;
    Audio_Device* dev_ = nullptr;
};

HWTEST_F(AudioDdkTest, InitBusinessError, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, Init()).WillOnce(Return(AUDIO_DDK_IO_ERROR));
    EXPECT_EQ(OH_AudioDdk_Init(), AUDIO_DDK_IO_ERROR);
}

HWTEST_F(AudioDdkTest, InitIpcError, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, Init()).WillOnce(Return(-3));
    EXPECT_EQ(OH_AudioDdk_Init(), AUDIO_DDK_SERVICE_ERROR);
}

HWTEST_F(AudioDdkTest, ReleaseBusinessError, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, Release()).WillOnce(Return(AUDIO_DDK_IO_ERROR));
    EXPECT_EQ(OH_AudioDdk_Release(), AUDIO_DDK_IO_ERROR);
}

HWTEST_F(AudioDdkTest, ReleaseIpcError, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, Release()).WillOnce(Return(-3));
    EXPECT_EQ(OH_AudioDdk_Release(), AUDIO_DDK_SERVICE_ERROR);
}

HWTEST_F(AudioDdkTest, OpenBusinessError, TestSize.Level1)
{
    Audio_Device* opened = nullptr;
    EXPECT_CALL(*mockDdk_, Open(_, _, _)).WillOnce(Return(AUDIO_DDK_IO_ERROR));
    EXPECT_EQ(OH_AudioDdk_Open(0, 0, &opened), AUDIO_DDK_IO_ERROR);
    EXPECT_EQ(opened, nullptr);
}

HWTEST_F(AudioDdkTest, OpenIpcError, TestSize.Level1)
{
    Audio_Device* opened = nullptr;
    EXPECT_CALL(*mockDdk_, Open(_, _, _)).WillOnce(Return(-3));
    EXPECT_CALL(*mockDdk_, Close(_)).WillOnce(Return(AUDIO_DDK_SUCCESS));
    EXPECT_EQ(OH_AudioDdk_Open(0, 0, &opened), AUDIO_DDK_SERVICE_ERROR);
    EXPECT_EQ(opened, nullptr);
}

HWTEST_F(AudioDdkTest, CloseBusinessError, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, Close(_)).WillOnce(Return(AUDIO_DDK_IO_ERROR));
    EXPECT_EQ(OH_AudioDdk_Close(&dev_), AUDIO_DDK_IO_ERROR);
}

HWTEST_F(AudioDdkTest, CloseIpcError, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, Close(_)).WillOnce(Return(-3));
    EXPECT_EQ(OH_AudioDdk_Close(&dev_), AUDIO_DDK_SERVICE_ERROR);
}

HWTEST_F(AudioDdkTest, StartPlayBusinessError, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, StartPlay(_)).WillOnce(Return(AUDIO_DDK_IO_ERROR));
    EXPECT_EQ(OH_AudioDdk_StartPlay(dev_), AUDIO_DDK_IO_ERROR);
}

HWTEST_F(AudioDdkTest, StartPlayIpcError, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, StartPlay(_)).WillOnce(Return(-3));
    EXPECT_EQ(OH_AudioDdk_StartPlay(dev_), AUDIO_DDK_SERVICE_ERROR);
}

HWTEST_F(AudioDdkTest, StopPlayBusinessError, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, StopPlay(_)).WillOnce(Return(AUDIO_DDK_IO_ERROR));
    EXPECT_EQ(OH_AudioDdk_StopPlay(dev_), AUDIO_DDK_IO_ERROR);
}

HWTEST_F(AudioDdkTest, StopPlayIpcError, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, StopPlay(_)).WillOnce(Return(-3));
    EXPECT_EQ(OH_AudioDdk_StopPlay(dev_), AUDIO_DDK_SERVICE_ERROR);
}

HWTEST_F(AudioDdkTest, StartCaptureBusinessError, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, StartCaptureRead(_)).WillOnce(Return(AUDIO_DDK_IO_ERROR));
    EXPECT_EQ(OH_AudioDdk_StartCapture(dev_, nullptr, nullptr), AUDIO_DDK_IO_ERROR);
}

HWTEST_F(AudioDdkTest, StartCaptureIpcError, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, StartCaptureRead(_)).WillOnce(Return(-3));
    EXPECT_EQ(OH_AudioDdk_StartCapture(dev_, nullptr, nullptr), AUDIO_DDK_SERVICE_ERROR);
}

HWTEST_F(AudioDdkTest, StopCaptureBusinessError, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, StopCapture(_)).WillOnce(Return(AUDIO_DDK_IO_ERROR));
    EXPECT_EQ(OH_AudioDdk_StopCapture(dev_), AUDIO_DDK_IO_ERROR);
}

HWTEST_F(AudioDdkTest, StopCaptureIpcError, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, StopCapture(_)).WillOnce(Return(-3));
    EXPECT_EQ(OH_AudioDdk_StopCapture(dev_), AUDIO_DDK_SERVICE_ERROR);
}

HWTEST_F(AudioDdkTest, DrainBusinessError, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, Drain(_, _)).WillOnce(Return(AUDIO_DDK_IO_ERROR));
    EXPECT_EQ(OH_AudioDdk_Drain(dev_, 0), AUDIO_DDK_IO_ERROR);
}

HWTEST_F(AudioDdkTest, DrainIpcError, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, Drain(_, _)).WillOnce(Return(-3));
    EXPECT_EQ(OH_AudioDdk_Drain(dev_, 0), AUDIO_DDK_SERVICE_ERROR);
}

HWTEST_F(AudioDdkTest, FlushBusinessError, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, Flush(_, _)).WillOnce(Return(AUDIO_DDK_IO_ERROR));
    EXPECT_EQ(OH_AudioDdk_Flush(dev_, 1), AUDIO_DDK_IO_ERROR);
}

HWTEST_F(AudioDdkTest, FlushIpcError, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, Flush(_, _)).WillOnce(Return(-3));
    EXPECT_EQ(OH_AudioDdk_Flush(dev_, 1), AUDIO_DDK_SERVICE_ERROR);
}

HWTEST_F(AudioDdkTest, WriteBusinessError, TestSize.Level1)
{
    uint8_t data[4] = {};
    uint32_t actual = 99;
    EXPECT_CALL(*mockDdk_, Write(_, _, _, _)).WillOnce(Return(AUDIO_DDK_IO_ERROR));
    EXPECT_EQ(OH_AudioDdk_Write(dev_, data, 4, &actual), AUDIO_DDK_IO_ERROR);
}

HWTEST_F(AudioDdkTest, WriteIpcError, TestSize.Level1)
{
    uint8_t data[4] = {};
    uint32_t actual = 99;
    EXPECT_CALL(*mockDdk_, Write(_, _, _, _)).WillOnce(Return(-3));
    EXPECT_EQ(OH_AudioDdk_Write(dev_, data, 4, &actual), AUDIO_DDK_SERVICE_ERROR);
}

HWTEST_F(AudioDdkTest, ReadBusinessError, TestSize.Level1)
{
    uint8_t data[4] = {};
    uint32_t actual = 99;
    bool overflow = true;
    EXPECT_CALL(*mockDdk_, Read(_, _, _, _, _)).WillOnce(Return(AUDIO_DDK_IO_ERROR));
    EXPECT_EQ(OH_AudioDdk_Read(dev_, data, 4, &actual, &overflow), AUDIO_DDK_IO_ERROR);
    EXPECT_EQ(actual, 0U);
    EXPECT_FALSE(overflow);
}

HWTEST_F(AudioDdkTest, ReadIpcError, TestSize.Level1)
{
    uint8_t data[4] = {};
    uint32_t actual = 99;
    bool overflow = true;
    EXPECT_CALL(*mockDdk_, Read(_, _, _, _, _)).WillOnce(Return(-3));
    EXPECT_EQ(OH_AudioDdk_Read(dev_, data, 4, &actual, &overflow), AUDIO_DDK_SERVICE_ERROR);
    EXPECT_EQ(actual, 0U);
    EXPECT_FALSE(overflow);
}

HWTEST_F(AudioDdkTest, SetVolumeBusinessError, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, SetVolume(_, _, _, _)).WillOnce(Return(AUDIO_DDK_IO_ERROR));
    EXPECT_EQ(OH_AudioDdk_SetVolume(dev_, 0, 0, -768), AUDIO_DDK_IO_ERROR);
}

HWTEST_F(AudioDdkTest, SetVolumeIpcError, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, SetVolume(_, _, _, _)).WillOnce(Return(-3));
    EXPECT_EQ(OH_AudioDdk_SetVolume(dev_, 0, 0, -768), AUDIO_DDK_SERVICE_ERROR);
}

HWTEST_F(AudioDdkTest, GetVolumeBusinessError, TestSize.Level1)
{
    int16_t volume = 123;
    EXPECT_CALL(*mockDdk_, GetVolume(_, _, _, _)).WillOnce(Return(AUDIO_DDK_IO_ERROR));
    EXPECT_EQ(OH_AudioDdk_GetVolume(dev_, 0, 0, &volume), AUDIO_DDK_IO_ERROR);
}

HWTEST_F(AudioDdkTest, GetVolumeIpcError, TestSize.Level1)
{
    int16_t volume = 123;
    EXPECT_CALL(*mockDdk_, GetVolume(_, _, _, _)).WillOnce(Return(-3));
    EXPECT_EQ(OH_AudioDdk_GetVolume(dev_, 0, 0, &volume), AUDIO_DDK_SERVICE_ERROR);
}

HWTEST_F(AudioDdkTest, SetMuteBusinessError, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, SetMute(_, _, _, _)).WillOnce(Return(AUDIO_DDK_IO_ERROR));
    EXPECT_EQ(OH_AudioDdk_SetMute(dev_, 1, 0, true), AUDIO_DDK_IO_ERROR);
}

HWTEST_F(AudioDdkTest, SetMuteIpcError, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, SetMute(_, _, _, _)).WillOnce(Return(-3));
    EXPECT_EQ(OH_AudioDdk_SetMute(dev_, 1, 0, true), AUDIO_DDK_SERVICE_ERROR);
}

HWTEST_F(AudioDdkTest, GetMuteBusinessError, TestSize.Level1)
{
    bool muted = true;
    EXPECT_CALL(*mockDdk_, GetMute(_, _, _, _)).WillOnce(Return(AUDIO_DDK_IO_ERROR));
    EXPECT_EQ(OH_AudioDdk_GetMute(dev_, 0, 0, &muted), AUDIO_DDK_IO_ERROR);
}

HWTEST_F(AudioDdkTest, GetMuteIpcError, TestSize.Level1)
{
    bool muted = true;
    EXPECT_CALL(*mockDdk_, GetMute(_, _, _, _)).WillOnce(Return(-3));
    EXPECT_EQ(OH_AudioDdk_GetMute(dev_, 0, 0, &muted), AUDIO_DDK_SERVICE_ERROR);
}

HWTEST_F(AudioDdkTest, GetVolumeRangeBusinessError, TestSize.Level1)
{
    AudioVolumeRange range {};
    EXPECT_CALL(*mockDdk_, GetVolumeRange(_, _, _, _)).WillOnce(Return(AUDIO_DDK_IO_ERROR));
    EXPECT_EQ(OH_AudioDdk_GetVolumeRange(dev_, 0, 0, &range), AUDIO_DDK_IO_ERROR);
}

HWTEST_F(AudioDdkTest, GetVolumeRangeIpcError, TestSize.Level1)
{
    AudioVolumeRange range {};
    EXPECT_CALL(*mockDdk_, GetVolumeRange(_, _, _, _)).WillOnce(Return(-3));
    EXPECT_EQ(OH_AudioDdk_GetVolumeRange(dev_, 0, 0, &range), AUDIO_DDK_SERVICE_ERROR);
}

HWTEST_F(AudioDdkTest, GetControlCapabilitiesBusinessError, TestSize.Level1)
{
    AudioControlCapabilities caps {};
    EXPECT_CALL(*mockDdk_, GetControlCapabilities(_, _, _, _)).WillOnce(Return(AUDIO_DDK_IO_ERROR));
    EXPECT_EQ(OH_AudioDdk_GetControlCapabilities(dev_, 0, 0, &caps), AUDIO_DDK_IO_ERROR);
}

HWTEST_F(AudioDdkTest, GetControlCapabilitiesIpcError, TestSize.Level1)
{
    AudioControlCapabilities caps {};
    EXPECT_CALL(*mockDdk_, GetControlCapabilities(_, _, _, _)).WillOnce(Return(-3));
    EXPECT_EQ(OH_AudioDdk_GetControlCapabilities(dev_, 0, 0, &caps), AUDIO_DDK_SERVICE_ERROR);
}

HWTEST_F(AudioDdkTest, SendVendorRequestBusinessError, TestSize.Level1)
{
    uint32_t actual = 99;
    EXPECT_CALL(*mockDdk_, SendVendorRequest(_, _, _, _, _, _, _, _, _)).WillOnce(Return(AUDIO_DDK_IO_ERROR));
    EXPECT_EQ(OH_AudioDdk_SendVendorRequest(dev_, 0x40, 1, 0, 0, nullptr, 0, &actual), AUDIO_DDK_IO_ERROR);
}

HWTEST_F(AudioDdkTest, SendVendorRequestIpcError, TestSize.Level1)
{
    uint32_t actual = 99;
    EXPECT_CALL(*mockDdk_, SendVendorRequest(_, _, _, _, _, _, _, _, _)).WillOnce(Return(-3));
    EXPECT_EQ(OH_AudioDdk_SendVendorRequest(dev_, 0x40, 1, 0, 0, nullptr, 0, &actual), AUDIO_DDK_SERVICE_ERROR);
}

HWTEST_F(AudioDdkTest, GetConfigParamsListBusinessError, TestSize.Level1)
{
    AudioParamsInfo list[32] = {};
    EXPECT_CALL(*mockDdk_, GetParams(_, _)).WillOnce(Return(AUDIO_DDK_IO_ERROR));
    uint32_t arrayCount1 = static_cast<uint32_t>(std::size(list));
    EXPECT_EQ(OH_AudioDdk_GetConfigParamsList(dev_, list, &arrayCount1), AUDIO_DDK_IO_ERROR);
}

HWTEST_F(AudioDdkTest, GetConfigParamsListIpcError, TestSize.Level1)
{
    AudioParamsInfo list[32] = {};
    EXPECT_CALL(*mockDdk_, GetParams(_, _)).WillOnce(Return(-3));
    uint32_t arrayCount2 = static_cast<uint32_t>(std::size(list));
    EXPECT_EQ(OH_AudioDdk_GetConfigParamsList(dev_, list, &arrayCount2), AUDIO_DDK_SERVICE_ERROR);
}

HWTEST_F(AudioDdkTest, SetConfigParamsBusinessError, TestSize.Level1)
{
    AudioParamsInfo params { 48000, 2, AUDIO_PCM_16, 0, 1, 192 };
    EXPECT_CALL(*mockDdk_, SetParams(_, _)).WillOnce(Return(AUDIO_DDK_IO_ERROR));
    EXPECT_EQ(OH_AudioDdk_SetConfigParams(dev_, &params), AUDIO_DDK_IO_ERROR);
}

HWTEST_F(AudioDdkTest, SetConfigParamsIpcError, TestSize.Level1)
{
    AudioParamsInfo params { 48000, 2, AUDIO_PCM_16, 0, 1, 192 };
    EXPECT_CALL(*mockDdk_, SetParams(_, _)).WillOnce(Return(-3));
    EXPECT_EQ(OH_AudioDdk_SetConfigParams(dev_, &params), AUDIO_DDK_SERVICE_ERROR);
}

HWTEST_F(AudioDdkTest, GetClockSourcesBusinessError, TestSize.Level1)
{
    AudioClockSourceInfo sources[32] = {};
    EXPECT_CALL(*mockDdk_, GetClockSources(_, _)).WillOnce(Return(AUDIO_DDK_IO_ERROR));
    uint32_t arrayCount3 = 1;
    EXPECT_EQ(OH_AudioDdk_GetClockSources(dev_, sources, &arrayCount3), AUDIO_DDK_IO_ERROR);
}

HWTEST_F(AudioDdkTest, GetClockSourcesIpcError, TestSize.Level1)
{
    AudioClockSourceInfo sources[32] = {};
    EXPECT_CALL(*mockDdk_, GetClockSources(_, _)).WillOnce(Return(-3));
    uint32_t arrayCount4 = 1;
    EXPECT_EQ(OH_AudioDdk_GetClockSources(dev_, sources, &arrayCount4), AUDIO_DDK_SERVICE_ERROR);
}

HWTEST_F(AudioDdkTest, SetClockSourceBusinessError, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, SetClockSource(_, _)).WillOnce(Return(AUDIO_DDK_IO_ERROR));
    EXPECT_EQ(OH_AudioDdk_SetClockSource(dev_, 30), AUDIO_DDK_IO_ERROR);
}

HWTEST_F(AudioDdkTest, SetClockSourceIpcError, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, SetClockSource(_, _)).WillOnce(Return(-3));
    EXPECT_EQ(OH_AudioDdk_SetClockSource(dev_, 30), AUDIO_DDK_SERVICE_ERROR);
}

HWTEST_F(AudioDdkTest, InitSuccess, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, Init()).WillOnce(Return(AUDIO_DDK_SUCCESS));
    EXPECT_EQ(OH_AudioDdk_Init(), AUDIO_DDK_SUCCESS);
}

HWTEST_F(AudioDdkTest, ReleaseSuccess, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, Release()).WillOnce(Return(AUDIO_DDK_SUCCESS));
    EXPECT_EQ(OH_AudioDdk_Release(), AUDIO_DDK_SUCCESS);
    EXPECT_EQ(OH_AudioDdk_Release(), AUDIO_DDK_INIT_ERROR);
}

HWTEST_F(AudioDdkTest, ReleaseWithoutInit, TestSize.Level1)
{
    OHOS::sptr<Hdi::IAudioDdk> empty;
    SetDdk(empty);
    EXPECT_EQ(OH_AudioDdk_Release(), AUDIO_DDK_INIT_ERROR);
}

HWTEST_F(AudioDdkTest, OpenSuccessForwardsDeviceAndInterface, TestSize.Level1)
{
    constexpr uint64_t deviceId = (uint64_t { 7 } << 32) | 15;
    EXPECT_CALL(*mockDdk_, Open(deviceId, 2, _)).WillOnce([](uint64_t, uint8_t, Hdi::AudioDdkDevice& output) {
        output.busNum = 7;
        output.devAddr = 15;
        return AUDIO_DDK_SUCCESS;
    });
    Audio_Device* opened = nullptr;
    ASSERT_EQ(OH_AudioDdk_Open(deviceId, 2, &opened), AUDIO_DDK_SUCCESS);
    ASSERT_NE(opened, nullptr);
    EXPECT_CALL(*mockDdk_, Close(_)).WillOnce([](const Hdi::AudioDdkDevice& device) {
        EXPECT_EQ(device.busNum, 7U);
        EXPECT_EQ(device.devAddr, 15U);
        return AUDIO_DDK_SUCCESS;
    });
    EXPECT_EQ(OH_AudioDdk_Close(&opened), AUDIO_DDK_SUCCESS);
    EXPECT_EQ(opened, nullptr);
    DeleteAudioDevice(&opened);
}

HWTEST_F(AudioDdkTest, CloseFailureRetainsHandleForRetry, TestSize.Level1)
{
    Audio_Device* original = dev_;
    EXPECT_CALL(*mockDdk_, Close(_)).WillOnce(Return(AUDIO_DDK_TIMEOUT));
    EXPECT_EQ(OH_AudioDdk_Close(&dev_), AUDIO_DDK_TIMEOUT);
    EXPECT_EQ(dev_, original);
    EXPECT_CALL(*mockDdk_, Close(_)).WillOnce(Return(AUDIO_DDK_SUCCESS));
    EXPECT_EQ(OH_AudioDdk_Close(&dev_), AUDIO_DDK_SUCCESS);
    EXPECT_EQ(dev_, nullptr);
}

HWTEST_F(AudioDdkTest, CloseMissingRemoteResourceClearsLocalHandle, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, Close(_)).WillOnce(Return(AUDIO_DDK_DEVICE_NOT_FOUND));
    EXPECT_EQ(OH_AudioDdk_Close(&dev_), AUDIO_DDK_SUCCESS);
    EXPECT_EQ(dev_, nullptr);
}

HWTEST_F(AudioDdkTest, OldHandleRejectsReplacedConnection, TestSize.Level1)
{
    OHOS::sptr<Hdi::IAudioDdk> ddk = mockDdk_;
    SetDdk(ddk);
    EXPECT_EQ(OH_AudioDdk_StartPlay(dev_), AUDIO_DDK_SERVICE_ERROR);
}

HWTEST_F(AudioDdkTest, StartPlaySuccess, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, StartPlay(_)).WillOnce(Return(AUDIO_DDK_SUCCESS));
    EXPECT_EQ(OH_AudioDdk_StartPlay(dev_), AUDIO_DDK_SUCCESS);
}

HWTEST_F(AudioDdkTest, StopPlaySuccess, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, StopPlay(_)).WillOnce(Return(AUDIO_DDK_SUCCESS));
    EXPECT_EQ(OH_AudioDdk_StopPlay(dev_), AUDIO_DDK_SUCCESS);
}

HWTEST_F(AudioDdkTest, DrainSuccess, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, Drain(_, 0)).WillOnce(Return(AUDIO_DDK_SUCCESS));
    EXPECT_EQ(OH_AudioDdk_Drain(dev_, 0), AUDIO_DDK_SUCCESS);
}

HWTEST_F(AudioDdkTest, FlushSuccess, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, Flush(_, 1)).WillOnce(Return(AUDIO_DDK_SUCCESS));
    EXPECT_EQ(OH_AudioDdk_Flush(dev_, 1), AUDIO_DDK_SUCCESS);
}

HWTEST_F(AudioDdkTest, StopCaptureSuccess, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, StopCapture(_)).WillOnce(Return(AUDIO_DDK_SUCCESS));
    EXPECT_EQ(OH_AudioDdk_StopCapture(dev_), AUDIO_DDK_SUCCESS);
}

HWTEST_F(AudioDdkTest, SetClockSourceSuccess, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, SetClockSource(_, 30)).WillOnce(Return(AUDIO_DDK_SUCCESS));
    EXPECT_EQ(OH_AudioDdk_SetClockSource(dev_, 30), AUDIO_DDK_SUCCESS);
}

// 两个空回调选择主动 Read，验证调用独立的 IPC 方法。
HWTEST_F(AudioDdkTest, CaptureReadUsesDedicatedHdiEntry, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, StartCaptureRead(_)).WillOnce(Return(AUDIO_DDK_SUCCESS));
    EXPECT_EQ(OH_AudioDdk_StartCapture(dev_, nullptr, nullptr), AUDIO_DDK_SUCCESS);
}





HWTEST_F(AudioDdkTest, CaptureRejectsMixedCallbacks, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_StartCapture(dev_, CaptureData, nullptr), AUDIO_DDK_INVALID_PARAMETER);
    EXPECT_EQ(OH_AudioDdk_StartCapture(dev_, nullptr, CaptureError), AUDIO_DDK_INVALID_PARAMETER);
}

HWTEST_F(AudioDdkTest, WriteReturnsPartialAcceptedCount, TestSize.Level1)
{
    uint8_t data[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    EXPECT_CALL(*mockDdk_, Write(_, _, 8, _))
        .WillOnce([&data](const Hdi::AudioDdkDevice&, const std::vector<uint8_t>& payload, uint32_t, int32_t& actual) {
            EXPECT_EQ(payload, std::vector<uint8_t>(data, data + 8));
            actual = 4;
            return AUDIO_DDK_SUCCESS;
        });
    uint32_t written = 99;
    EXPECT_EQ(OH_AudioDdk_Write(dev_, data, 8, &written), AUDIO_DDK_SUCCESS);
    EXPECT_EQ(written, 4U);
}

HWTEST_F(AudioDdkTest, WriteCapsPayloadAndPreservesOriginalRequestLength, TestSize.Level1)
{
    std::vector<uint8_t> data(65540, 0x37);
    EXPECT_CALL(*mockDdk_, Write(_, _, 65540, _))
        .WillOnce([](const Hdi::AudioDdkDevice&, const std::vector<uint8_t>& payload, uint32_t, int32_t& actual) {
            EXPECT_EQ(payload.size(), 65536U);
            EXPECT_TRUE(std::all_of(payload.begin(), payload.end(), [](uint8_t b) { return b == 0x37; }));
            actual = 65536;
            return AUDIO_DDK_SUCCESS;
        });
    uint32_t written = 0;
    EXPECT_EQ(OH_AudioDdk_Write(dev_, data.data(), data.size(), &written), AUDIO_DDK_SUCCESS);
    EXPECT_EQ(written, 65536U);
}

HWTEST_F(AudioDdkTest, WriteAcceptsZeroCountWhenQueueFull, TestSize.Level1)
{
    uint8_t data[4] = {};
    EXPECT_CALL(*mockDdk_, Write(_, _, 4, _))
        .WillOnce(testing::DoAll(testing::SetArgReferee<3>(0), Return(AUDIO_DDK_SUCCESS)));
    uint32_t written = 99;
    EXPECT_EQ(OH_AudioDdk_Write(dev_, data, 4, &written), AUDIO_DDK_SUCCESS);
    EXPECT_EQ(written, 0U);
}

HWTEST_F(AudioDdkTest, WriteRejectsInvalidResponseLength, TestSize.Level1)
{
    uint8_t data[4] = {};
    for (int32_t response : { -1, 5 }) {
        EXPECT_CALL(*mockDdk_, Write(_, _, 4, _))
            .WillOnce(testing::DoAll(testing::SetArgReferee<3>(response), Return(AUDIO_DDK_SUCCESS)));
        uint32_t written = 99;
        EXPECT_EQ(OH_AudioDdk_Write(dev_, data, 4, &written), AUDIO_DDK_SERVICE_ERROR);
    }
}

HWTEST_F(AudioDdkTest, ReadCopiesReturnedDataAndOverflow, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, Read(_, _, 8, _, _))
        .WillOnce(testing::DoAll(testing::SetArgReferee<1>(std::vector<uint8_t> { 1, 2, 3, 4 }),
            testing::SetArgReferee<3>(4), testing::SetArgReferee<4>(true), Return(AUDIO_DDK_SUCCESS)));
    uint8_t data[8] = {};
    uint32_t actual = 99;
    bool overflow = false;
    EXPECT_EQ(OH_AudioDdk_Read(dev_, data, 8, &actual, &overflow), AUDIO_DDK_SUCCESS);
    EXPECT_EQ(actual, 4U);
    EXPECT_TRUE(overflow);
    EXPECT_EQ((std::vector<uint8_t> { 1, 2, 3, 4 }), std::vector<uint8_t>(data, data + 4));
    EXPECT_EQ(data[4], 0);
}

HWTEST_F(AudioDdkTest, ReadEmptyResponseSucceeds, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, Read(_, _, 4, _, _)).WillOnce(Return(AUDIO_DDK_SUCCESS));
    uint8_t data[4] = {};
    uint32_t actual = 99;
    bool overflow = true;
    EXPECT_EQ(OH_AudioDdk_Read(dev_, data, 4, &actual, &overflow), AUDIO_DDK_SUCCESS);
    EXPECT_EQ(actual, 0U);
    EXPECT_FALSE(overflow);
}

HWTEST_F(AudioDdkTest, ReadRejectsMalformedLengthsAndClearsOutputs, TestSize.Level1)
{
    for (int32_t response : { -1, 5, 9 }) {
        EXPECT_CALL(*mockDdk_, Read(_, _, 8, _, _))
            .WillOnce(testing::DoAll(testing::SetArgReferee<1>(std::vector<uint8_t> { 1, 2, 3, 4 }),
                testing::SetArgReferee<3>(response), Return(AUDIO_DDK_SUCCESS)));
        uint8_t data[8] = {};
        uint32_t actual = 99;
        bool overflow = true;
        EXPECT_EQ(OH_AudioDdk_Read(dev_, data, 8, &actual, &overflow), AUDIO_DDK_SERVICE_ERROR);
        EXPECT_EQ(actual, 0U);
        EXPECT_FALSE(overflow);
    }
}

HWTEST_F(AudioDdkTest, SetVolumeForwardsRawDbValueAndChannel, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, SetVolume(_, 1, 2, -768)).WillOnce(Return(AUDIO_DDK_SUCCESS));
    EXPECT_EQ(OH_AudioDdk_SetVolume(dev_, 1, 2, -768), AUDIO_DDK_SUCCESS);
}

HWTEST_F(AudioDdkTest, GetVolumeReturnsDeviceValue, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, GetVolume(_, 0, 1, _))
        .WillOnce(testing::DoAll(testing::SetArgReferee<3>(-768), Return(AUDIO_DDK_SUCCESS)));
    int16_t volume = 0;
    EXPECT_EQ(OH_AudioDdk_GetVolume(dev_, 0, 1, &volume), AUDIO_DDK_SUCCESS);
    EXPECT_EQ(volume, -768);
}

HWTEST_F(AudioDdkTest, SetMuteForwardsDirectionAndState, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, SetMute(_, 1, 0, true)).WillOnce(Return(AUDIO_DDK_SUCCESS));
    EXPECT_EQ(OH_AudioDdk_SetMute(dev_, 1, 0, true), AUDIO_DDK_SUCCESS);
}

HWTEST_F(AudioDdkTest, GetMuteReturnsDeviceState, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, GetMute(_, 0, 2, _))
        .WillOnce(testing::DoAll(testing::SetArgReferee<3>(true), Return(AUDIO_DDK_SUCCESS)));
    bool mute = false;
    EXPECT_EQ(OH_AudioDdk_GetMute(dev_, 0, 2, &mute), AUDIO_DDK_SUCCESS);
    EXPECT_TRUE(mute);
}

HWTEST_F(AudioDdkTest, GetVolumeRangeCopiesFixedPointFields, TestSize.Level1)
{
    Hdi::AudioVolumeRange expected { -15360, 0, 128 };
    EXPECT_CALL(*mockDdk_, GetVolumeRange(_, 1, 0, _))
        .WillOnce(testing::DoAll(testing::SetArgReferee<3>(expected), Return(AUDIO_DDK_SUCCESS)));
    AudioVolumeRange range {};
    EXPECT_EQ(OH_AudioDdk_GetVolumeRange(dev_, 1, 0, &range), AUDIO_DDK_SUCCESS);
    EXPECT_EQ(range.min, -15360);
    EXPECT_EQ(range.max, 0);
    EXPECT_EQ(range.step, 128);
}

HWTEST_F(AudioDdkTest, GetControlCapabilitiesCopiesIndependentFlags, TestSize.Level1)
{
    Hdi::AudioControlCapabilities expected { true, false, true, false };
    EXPECT_CALL(*mockDdk_, GetControlCapabilities(_, 0, 0, _))
        .WillOnce(testing::DoAll(testing::SetArgReferee<3>(expected), Return(AUDIO_DDK_SUCCESS)));
    AudioControlCapabilities caps {};
    EXPECT_EQ(OH_AudioDdk_GetControlCapabilities(dev_, 0, 0, &caps), AUDIO_DDK_SUCCESS);
    EXPECT_TRUE(caps.volumeReadable);
    EXPECT_FALSE(caps.volumeWritable);
    EXPECT_TRUE(caps.muteReadable);
    EXPECT_FALSE(caps.muteWritable);
}

HWTEST_F(AudioDdkTest, GetConfigParamsCopiesFieldsAndTerminatesList, TestSize.Level1)
{
    Hdi::AudioParamsInfo expected { 48000, 2, Hdi::AUDIO_PCM_24_IN32, 0, 3, 384 };
    EXPECT_CALL(*mockDdk_, GetParams(_, _))
        .WillOnce(testing::DoAll(
            testing::SetArgReferee<1>(std::vector<Hdi::AudioParamsInfo> { expected }), Return(AUDIO_DDK_SUCCESS)));
    AudioParamsInfo list[32] = {};
    list[1].sampleRate = 123;
    uint32_t arrayCount5 = static_cast<uint32_t>(std::size(list));
    EXPECT_EQ(OH_AudioDdk_GetConfigParamsList(dev_, list, &arrayCount5), AUDIO_DDK_SUCCESS);
    EXPECT_EQ(list[0].sampleRate, 48000U);
    EXPECT_EQ(list[0].channels, 2);
    EXPECT_EQ(list[0].format, AUDIO_PCM_24_IN32);
    EXPECT_EQ(list[0].endpoint, 3);
    EXPECT_EQ(list[0].maxPacketSize, 384);
    EXPECT_EQ(list[1].sampleRate, 123U);
}

HWTEST_F(AudioDdkTest, GetConfigParamsReturnsAllEntries, TestSize.Level1)
{
    std::vector<Hdi::AudioParamsInfo> reply(33);
    for (size_t i = 0; i < reply.size(); i++)
        reply[i].sampleRate = 8000 + i;
    EXPECT_CALL(*mockDdk_, GetParams(_, _))
        .WillOnce(testing::DoAll(testing::SetArgReferee<1>(reply), Return(AUDIO_DDK_SUCCESS)));
    AudioParamsInfo list[33] = {};
    list[32].sampleRate = 123;
    uint32_t arrayCount6 = static_cast<uint32_t>(std::size(list));
    EXPECT_EQ(OH_AudioDdk_GetConfigParamsList(dev_, list, &arrayCount6), AUDIO_DDK_SUCCESS);
    EXPECT_EQ(list[31].sampleRate, 8031U);
    EXPECT_EQ(list[32].sampleRate, 8032U);
}

HWTEST_F(AudioDdkTest, SetConfigParamsForwardsSelectionAndIgnoresReadOnlyPacketSize, TestSize.Level1)
{
    AudioParamsInfo params { 96000, 2, AUDIO_PCM_24_PACKED, 0, 3, 999 };
    EXPECT_CALL(*mockDdk_, SetParams(_, _)).WillOnce([](const Hdi::AudioDdkDevice&, const Hdi::AudioParamsInfo& value) {
        EXPECT_EQ(value.sampleRate, 96000U);
        EXPECT_EQ(value.channels, 2);
        EXPECT_EQ(value.format, Hdi::AUDIO_PCM_24_PACKED);
        EXPECT_EQ(value.direction, 0);
        EXPECT_EQ(value.endpoint, 3);
        EXPECT_EQ(value.maxPacketSize, 0);
        return AUDIO_DDK_SUCCESS;
    });
    EXPECT_EQ(OH_AudioDdk_SetConfigParams(dev_, &params), AUDIO_DDK_SUCCESS);
}

HWTEST_F(AudioDdkTest, SetConfigParamsRejectsInvalidFields, TestSize.Level1)
{
    const AudioParamsInfo good { 48000, 2, AUDIO_PCM_16, 0, 1, 192 };
    for (int field = 0; field < 6; field++) {
        auto params = good;
        if (field == 0)
            params.sampleRate = 0;
        if (field == 1)
            params.channels = 0;
        if (field == 2)
            params.channels = 9;
        if (field == 3)
            params.direction = 2;
        if (field == 4)
            params.endpoint = 0;
        if (field == 5)
            params.format = static_cast<AudioPcmFormat>(255);
        EXPECT_EQ(OH_AudioDdk_SetConfigParams(dev_, &params), AUDIO_DDK_INVALID_PARAMETER);
    }
}

HWTEST_F(AudioDdkTest, GetClockSourcesReturnsCountAndTerminatesLongName, TestSize.Level1)
{
    Hdi::AudioClockSourceInfo source {};
    source.clockId = 30;
    source.controls = 3;
    source.clockName.assign(100, 'A');
    EXPECT_CALL(*mockDdk_, GetClockSources(_, _))
        .WillOnce(testing::DoAll(
            testing::SetArgReferee<1>(std::vector<Hdi::AudioClockSourceInfo> { source }), Return(AUDIO_DDK_SUCCESS)));
    AudioClockSourceInfo output[32] = {};
    uint32_t arrayCount7 = static_cast<uint32_t>(std::size(output));
    EXPECT_EQ(OH_AudioDdk_GetClockSources(dev_, output, &arrayCount7), AUDIO_DDK_SUCCESS);
    EXPECT_EQ(output[0].clockId, 30);
    EXPECT_EQ(output[0].controls, 3);
    EXPECT_EQ(output[0].clockName[62], 'A');
    EXPECT_EQ(output[0].clockName[63], '\0');
}

HWTEST_F(AudioDdkTest, GetClockSourcesEmptyListReturnsZero, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, GetClockSources(_, _)).WillOnce(Return(AUDIO_DDK_SUCCESS));
    AudioClockSourceInfo output[32] = {};
    uint32_t arrayCount8 = static_cast<uint32_t>(std::size(output));
    EXPECT_EQ(OH_AudioDdk_GetClockSources(dev_, output, &arrayCount8), 0);
}

HWTEST_F(AudioDdkTest, VendorOutPreservesFieldsAndPayload, TestSize.Level1)
{
    uint8_t data[] = { 1, 2, 3 };
    EXPECT_CALL(*mockDdk_, SendVendorRequest(_, 0x40, 0x77, 0x1234, 0x5678, _, 3, _, _))
        .WillOnce([](const Hdi::AudioDdkDevice&, uint8_t, uint8_t, uint16_t, uint16_t,
                      const std::vector<uint8_t>& payload, uint32_t, std::vector<uint8_t>&, uint32_t& actual) {
            EXPECT_EQ(payload, (std::vector<uint8_t> { 1, 2, 3 }));
            actual = 3;
            return AUDIO_DDK_SUCCESS;
        });
    uint32_t transferred = 0;
    EXPECT_EQ(
        OH_AudioDdk_SendVendorRequest(dev_, 0x40, 0x77, 0x1234, 0x5678, data, 3, &transferred), AUDIO_DDK_SUCCESS);
    EXPECT_EQ(transferred, 3U);
}

HWTEST_F(AudioDdkTest, VendorInUsesEmptyInputAndCopiesActualResponse, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, SendVendorRequest(_, 0xC0, 1, 0, 0, _, 4, _, _))
        .WillOnce([](const Hdi::AudioDdkDevice&, uint8_t, uint8_t, uint16_t, uint16_t,
                      const std::vector<uint8_t>& input, uint32_t, std::vector<uint8_t>& output, uint32_t& actual) {
            EXPECT_TRUE(input.empty());
            output = { 0xAB, 0xCD };
            actual = 2;
            return AUDIO_DDK_SUCCESS;
        });
    uint8_t data[4] = {};
    uint32_t transferred = 0;
    EXPECT_EQ(OH_AudioDdk_SendVendorRequest(dev_, 0xC0, 1, 0, 0, data, 4, &transferred), AUDIO_DDK_SUCCESS);
    EXPECT_EQ(transferred, 2U);
    EXPECT_EQ(data[0], 0xAB);
    EXPECT_EQ(data[1], 0xCD);
    EXPECT_EQ(data[2], 0);
}

HWTEST_F(AudioDdkTest, VendorInRejectsResponseLargerThanPayloadOrCapacity, TestSize.Level1)
{
    for (uint32_t response : { 3U, 5U }) {
        EXPECT_CALL(*mockDdk_, SendVendorRequest(_, _, _, _, _, _, _, _, _))
            .WillOnce(testing::DoAll(testing::SetArgReferee<7>(std::vector<uint8_t> { 1, 2 }),
                testing::SetArgReferee<8>(response), Return(AUDIO_DDK_SUCCESS)));
        uint8_t data[4] = {};
        uint32_t actual = 99;
        EXPECT_EQ(OH_AudioDdk_SendVendorRequest(dev_, 0xC0, 1, 0, 0, data, 4, &actual), AUDIO_DDK_SERVICE_ERROR);
        EXPECT_EQ(actual, 0U);
    }
}

HWTEST_F(AudioDdkTest, VendorZeroLengthAllowsNullDataAndCount, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, SendVendorRequest(_, 0x40, 1, 0, 0, _, 0, _, _)).WillOnce(Return(AUDIO_DDK_SUCCESS));
    EXPECT_EQ(OH_AudioDdk_SendVendorRequest(dev_, 0x40, 1, 0, 0, nullptr, 0, nullptr), AUDIO_DDK_SUCCESS);
}

HWTEST_F(AudioDdkTest, VendorRejectsLengthBeyondUsbLimit, TestSize.Level1)
{
    uint8_t data = 0;
    EXPECT_EQ(OH_AudioDdk_SendVendorRequest(dev_, 0x40, 1, 0, 0, &data, 65536, nullptr), AUDIO_DDK_INVALID_PARAMETER);
}

HWTEST_F(AudioDdkTest, OpenInvalidParameter, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_Open(0, 0, nullptr), AUDIO_DDK_INVALID_PARAMETER);
}

HWTEST_F(AudioDdkTest, CloseInvalidParameter, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_Close(nullptr), AUDIO_DDK_INVALID_PARAMETER);
}

HWTEST_F(AudioDdkTest, StartPlayInvalidParameter, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_StartPlay(nullptr), AUDIO_DDK_INVALID_PARAMETER);
}

HWTEST_F(AudioDdkTest, StopPlayInvalidParameter, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_StopPlay(nullptr), AUDIO_DDK_INVALID_PARAMETER);
}

HWTEST_F(AudioDdkTest, StartCaptureInvalidParameter, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_StartCapture(nullptr, nullptr, nullptr), AUDIO_DDK_INVALID_PARAMETER);
}

HWTEST_F(AudioDdkTest, StopCaptureInvalidParameter, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_StopCapture(nullptr), AUDIO_DDK_INVALID_PARAMETER);
}

HWTEST_F(AudioDdkTest, DrainInvalidParameter, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_Drain(nullptr, 0), AUDIO_DDK_INVALID_PARAMETER);
}

HWTEST_F(AudioDdkTest, FlushInvalidParameter, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_Flush(nullptr, 0), AUDIO_DDK_INVALID_PARAMETER);
}

HWTEST_F(AudioDdkTest, WriteInvalidParameter, TestSize.Level1)
{
    uint32_t actual = 0;
    EXPECT_EQ(OH_AudioDdk_Write(dev_, nullptr, 4, &actual), AUDIO_DDK_INVALID_PARAMETER);
}

HWTEST_F(AudioDdkTest, ReadInvalidParameter, TestSize.Level1)
{
    uint8_t data[4] = {};
    uint32_t actual = 0;
    EXPECT_EQ(OH_AudioDdk_Read(dev_, data, 4, &actual, nullptr), AUDIO_DDK_INVALID_PARAMETER);
}

HWTEST_F(AudioDdkTest, SetVolumeInvalidParameter, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_SetVolume(nullptr, 0, 0, 0), AUDIO_DDK_INVALID_PARAMETER);
}

HWTEST_F(AudioDdkTest, GetVolumeInvalidParameter, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_GetVolume(dev_, 0, 0, nullptr), AUDIO_DDK_INVALID_PARAMETER);
}

HWTEST_F(AudioDdkTest, SetMuteInvalidParameter, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_SetMute(nullptr, 0, 0, false), AUDIO_DDK_INVALID_PARAMETER);
}

HWTEST_F(AudioDdkTest, GetMuteInvalidParameter, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_GetMute(dev_, 0, 0, nullptr), AUDIO_DDK_INVALID_PARAMETER);
}

HWTEST_F(AudioDdkTest, GetVolumeRangeInvalidParameter, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_GetVolumeRange(dev_, 0, 0, nullptr), AUDIO_DDK_INVALID_PARAMETER);
}

HWTEST_F(AudioDdkTest, GetControlCapabilitiesInvalidParameter, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_GetControlCapabilities(dev_, 0, 0, nullptr), AUDIO_DDK_INVALID_PARAMETER);
}

HWTEST_F(AudioDdkTest, SendVendorRequestInvalidParameter, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_SendVendorRequest(dev_, 0x40, 1, 0, 0, nullptr, 1, nullptr), AUDIO_DDK_INVALID_PARAMETER);
}

HWTEST_F(AudioDdkTest, GetConfigParamsListInvalidParameter, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_GetConfigParamsList(dev_, nullptr, nullptr), AUDIO_DDK_INVALID_PARAMETER);
}

HWTEST_F(AudioDdkTest, SetConfigParamsInvalidParameter, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_SetConfigParams(dev_, nullptr), AUDIO_DDK_INVALID_PARAMETER);
}

HWTEST_F(AudioDdkTest, GetClockSourcesInvalidParameter, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_GetClockSources(dev_, nullptr, nullptr), AUDIO_DDK_INVALID_PARAMETER);
}

HWTEST_F(AudioDdkTest, SetClockSourceInvalidParameter, TestSize.Level1)
{
    EXPECT_EQ(OH_AudioDdk_SetClockSource(nullptr, 30), AUDIO_DDK_INVALID_PARAMETER);
}

HWTEST_F(AudioDdkTest, DirectionsRejectValuesBeyondPlayAndCapture, TestSize.Level1)
{
    int16_t volume = 0;
    bool muted = false;
    AudioVolumeRange range {};
    AudioControlCapabilities caps {};
    EXPECT_EQ(OH_AudioDdk_Drain(dev_, 2), AUDIO_DDK_INVALID_PARAMETER);
    EXPECT_EQ(OH_AudioDdk_Flush(dev_, 2), AUDIO_DDK_INVALID_PARAMETER);
    EXPECT_EQ(OH_AudioDdk_SetVolume(dev_, 2, 0, 0), AUDIO_DDK_INVALID_PARAMETER);
    EXPECT_EQ(OH_AudioDdk_GetVolume(dev_, 2, 0, &volume), AUDIO_DDK_INVALID_PARAMETER);
    EXPECT_EQ(OH_AudioDdk_SetMute(dev_, 2, 0, false), AUDIO_DDK_INVALID_PARAMETER);
    EXPECT_EQ(OH_AudioDdk_GetMute(dev_, 2, 0, &muted), AUDIO_DDK_INVALID_PARAMETER);
    EXPECT_EQ(OH_AudioDdk_GetVolumeRange(dev_, 2, 0, &range), AUDIO_DDK_INVALID_PARAMETER);
    EXPECT_EQ(OH_AudioDdk_GetControlCapabilities(dev_, 2, 0, &caps), AUDIO_DDK_INVALID_PARAMETER);
}

HWTEST_F(AudioDdkTest, ReadWriteRejectZeroLength, TestSize.Level1)
{
    uint8_t data[4] = {};
    uint32_t actual = 0;
    bool overflow = false;
    EXPECT_EQ(OH_AudioDdk_Read(dev_, data, 0, &actual, &overflow), AUDIO_DDK_INVALID_PARAMETER);
    EXPECT_EQ(OH_AudioDdk_Write(dev_, data, 0, &actual), AUDIO_DDK_INVALID_PARAMETER);
}

HWTEST_F(AudioDdkTest, NullArgumentsEveryPosition, TestSize.Level1)
{
    uint8_t data[4] {};
    uint32_t actual {};
    bool overflow {};
    int16_t volume {};
    bool mute {};
    AudioVolumeRange range {};
    AudioControlCapabilities caps {};
    AudioParamsInfo params {};
    AudioClockSourceInfo clocks[32] {};
    Audio_Device* empty = nullptr;
    EXPECT_EQ(OH_AudioDdk_Close(&empty), AUDIO_DDK_INVALID_PARAMETER);
    EXPECT_EQ(OH_AudioDdk_Write(nullptr, data, 4, &actual), AUDIO_DDK_INVALID_PARAMETER);
    EXPECT_EQ(OH_AudioDdk_Write(dev_, data, 4, nullptr), AUDIO_DDK_INVALID_PARAMETER);
    EXPECT_EQ(OH_AudioDdk_Read(nullptr, data, 4, &actual, &overflow), AUDIO_DDK_INVALID_PARAMETER);
    EXPECT_EQ(OH_AudioDdk_Read(dev_, nullptr, 4, &actual, &overflow), AUDIO_DDK_INVALID_PARAMETER);
    EXPECT_EQ(OH_AudioDdk_Read(dev_, data, 4, nullptr, &overflow), AUDIO_DDK_INVALID_PARAMETER);
    EXPECT_EQ(OH_AudioDdk_GetVolume(nullptr, 0, 0, &volume), AUDIO_DDK_INVALID_PARAMETER);
    EXPECT_EQ(OH_AudioDdk_GetMute(nullptr, 0, 0, &mute), AUDIO_DDK_INVALID_PARAMETER);
    EXPECT_EQ(OH_AudioDdk_GetVolumeRange(nullptr, 0, 0, &range), AUDIO_DDK_INVALID_PARAMETER);
    EXPECT_EQ(OH_AudioDdk_GetControlCapabilities(nullptr, 0, 0, &caps), AUDIO_DDK_INVALID_PARAMETER);
    uint32_t arrayCount9 = 1;
    EXPECT_EQ(OH_AudioDdk_GetConfigParamsList(nullptr, &params, &arrayCount9), AUDIO_DDK_INVALID_PARAMETER);
    EXPECT_EQ(OH_AudioDdk_SetConfigParams(nullptr, &params), AUDIO_DDK_INVALID_PARAMETER);
    uint32_t arrayCount10 = static_cast<uint32_t>(std::size(clocks));
    EXPECT_EQ(OH_AudioDdk_GetClockSources(nullptr, clocks, &arrayCount10), AUDIO_DDK_INVALID_PARAMETER);
    EXPECT_EQ(OH_AudioDdk_SendVendorRequest(nullptr, 0, 0, 0, 0, nullptr, 0, nullptr), AUDIO_DDK_INVALID_PARAMETER);
}
HWTEST_F(AudioDdkTest, EveryInterfaceMissingConnection, TestSize.Level1)
{
    dev_->connection.reset();
    uint8_t data[4] {};
    uint32_t actual {};
    bool overflow {};
    int16_t volume {};
    bool mute {};
    AudioVolumeRange range {};
    AudioControlCapabilities caps {};
    AudioParamsInfo params { 48000, 2, AUDIO_PCM_16, 0, 1, 192 };
    AudioClockSourceInfo clocks[32] {};
    EXPECT_EQ(OH_AudioDdk_Close(&dev_), AUDIO_DDK_INIT_ERROR);
    EXPECT_EQ(OH_AudioDdk_StartPlay(dev_), AUDIO_DDK_INIT_ERROR);
    EXPECT_EQ(OH_AudioDdk_StopPlay(dev_), AUDIO_DDK_INIT_ERROR);
    EXPECT_EQ(OH_AudioDdk_StartCapture(dev_, nullptr, nullptr), AUDIO_DDK_INIT_ERROR);
    EXPECT_EQ(OH_AudioDdk_StopCapture(dev_), AUDIO_DDK_INIT_ERROR);
    EXPECT_EQ(OH_AudioDdk_Write(dev_, data, 4, &actual), AUDIO_DDK_INIT_ERROR);
    EXPECT_EQ(OH_AudioDdk_Read(dev_, data, 4, &actual, &overflow), AUDIO_DDK_INIT_ERROR);
    EXPECT_EQ(OH_AudioDdk_SetVolume(dev_, 0, 0, 0), AUDIO_DDK_INIT_ERROR);
    EXPECT_EQ(OH_AudioDdk_GetVolume(dev_, 0, 0, &volume), AUDIO_DDK_INIT_ERROR);
    EXPECT_EQ(OH_AudioDdk_SetMute(dev_, 0, 0, false), AUDIO_DDK_INIT_ERROR);
    EXPECT_EQ(OH_AudioDdk_GetMute(dev_, 0, 0, &mute), AUDIO_DDK_INIT_ERROR);
    EXPECT_EQ(OH_AudioDdk_GetVolumeRange(dev_, 0, 0, &range), AUDIO_DDK_INIT_ERROR);
    EXPECT_EQ(OH_AudioDdk_GetControlCapabilities(dev_, 0, 0, &caps), AUDIO_DDK_INIT_ERROR);
    EXPECT_EQ(OH_AudioDdk_Drain(dev_, 0), AUDIO_DDK_INIT_ERROR);
    EXPECT_EQ(OH_AudioDdk_Flush(dev_, 0), AUDIO_DDK_INIT_ERROR);
    EXPECT_EQ(OH_AudioDdk_SendVendorRequest(dev_, 0, 0, 0, 0, nullptr, 0, nullptr), AUDIO_DDK_INIT_ERROR);
    uint32_t arrayCount11 = 1;
    EXPECT_EQ(OH_AudioDdk_GetConfigParamsList(dev_, &params, &arrayCount11), AUDIO_DDK_INIT_ERROR);
    EXPECT_EQ(OH_AudioDdk_SetConfigParams(dev_, &params), AUDIO_DDK_INIT_ERROR);
    uint32_t arrayCount12 = static_cast<uint32_t>(std::size(clocks));
    EXPECT_EQ(OH_AudioDdk_GetClockSources(dev_, clocks, &arrayCount12), AUDIO_DDK_INIT_ERROR);
    EXPECT_EQ(OH_AudioDdk_SetClockSource(dev_, 1), AUDIO_DDK_INIT_ERROR);
}
HWTEST_F(AudioDdkTest, ConnectionStatesAndDiedClose, TestSize.Level1)
{
    auto original = g_connection;
    original->remoteDied = true;
    EXPECT_EQ(OH_AudioDdk_StartPlay(dev_), AUDIO_DDK_SERVICE_ERROR);
    EXPECT_EQ(OH_AudioDdk_Close(&dev_), AUDIO_DDK_SUCCESS);
    EXPECT_EQ(dev_, nullptr);
    original->remoteDied = false;
    g_ddk = nullptr;
    EXPECT_EQ(CheckConnection(original), AUDIO_DDK_INIT_ERROR);
    g_ddk = mockDdk_;
    g_connection = std::make_shared<AudioConnection>();
    EXPECT_EQ(CheckConnection(original), AUDIO_DDK_SERVICE_ERROR);
}
HWTEST_F(AudioDdkTest, CloseDeathDuringIpc, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, Close(_)).WillOnce([&](const Hdi::AudioDdkDevice&) {
        dev_->connection->remoteDied = true;
        return -3;
    });
    EXPECT_EQ(OH_AudioDdk_Close(&dev_), 0);
    EXPECT_EQ(dev_, nullptr);
}
HWTEST_F(AudioDdkTest, ReleaseConcurrentReplacement, TestSize.Level1)
{
    auto original = g_connection;
    EXPECT_CALL(*mockDdk_, Release()).WillOnce([&]() {
        g_connection = std::make_shared<AudioConnection>();
        return 0;
    });
    EXPECT_EQ(OH_AudioDdk_Release(), AUDIO_DDK_SERVICE_ERROR);
    EXPECT_NE(g_connection, original);
}
HWTEST_F(AudioDdkTest, ReleaseDeadConnection, TestSize.Level1)
{
    g_connection->remoteDied = true;
    EXPECT_EQ(OH_AudioDdk_Release(), AUDIO_DDK_SERVICE_ERROR);
    EXPECT_EQ(g_connection, nullptr);
}
HWTEST_F(AudioDdkTest, ReclaimConnectionLossAndCleanupFailure, TestSize.Level1)
{
    auto original = g_connection;
    EXPECT_CALL(*mockDdk_, Open(_, _, _)).WillOnce([&](uint64_t, uint8_t, Hdi::AudioDdkDevice&) {
        original->remoteDied = true;
        return -3;
    });
    Audio_Device* opened = nullptr;
    EXPECT_EQ(OH_AudioDdk_Open(0, 0, &opened), AUDIO_DDK_SERVICE_ERROR);
    original->remoteDied = false;
    EXPECT_CALL(*mockDdk_, Open(_, _, _)).WillOnce(Return(-3));
    EXPECT_CALL(*mockDdk_, Close(_)).WillOnce(Return(AUDIO_DDK_IO_ERROR));
    EXPECT_EQ(OH_AudioDdk_Open(0, 0, &opened), AUDIO_DDK_SERVICE_ERROR);
}
HWTEST_F(AudioDdkTest, DeathRecipientLifecycle, TestSize.Level1)
{
    auto expired = std::make_shared<AudioConnection>();
    AudioDdkDeathRecipient first(expired);
    expired.reset();
    first.OnRemoteDied({});
    AudioDdkDeathRecipient second(g_connection);
    second.OnRemoteDied({});
    EXPECT_FALSE(g_connection->remoteDied);
    auto original = g_connection;
    OHOS::sptr<AudioDdkDeathRecipient> recipient = new AudioDdkDeathRecipient(original);
    original->registration.recipient = recipient;
    recipient->OnRemoteDied({});
    EXPECT_TRUE(original->remoteDied);
    EXPECT_EQ(original->registration.recipient, nullptr);
    original->remoteDied = false;
    original->registration.recipient = recipient;
    g_connection = std::make_shared<AudioConnection>();
    recipient->OnRemoteDied({});
    EXPECT_TRUE(original->remoteDied);
    EXPECT_NE(original->registration.recipient, nullptr);
}

HWTEST_F(AudioDdkTest, WriteTraceLimitAndError, TestSize.Level1)
{
    dev_->pcmTraceWrites = 3;
    uint8_t data[1] { 1 };
    uint32_t actual {};
    EXPECT_CALL(*mockDdk_, Write(_, _, 1, _)).WillOnce(Return(0)).WillOnce(Return(AUDIO_DDK_IO_ERROR));
    EXPECT_EQ(OH_AudioDdk_Write(dev_, data, 1, &actual), 0);
    EXPECT_EQ(OH_AudioDdk_Write(dev_, data, 1, &actual), AUDIO_DDK_IO_ERROR);
}
HWTEST_F(AudioDdkTest, ClockEmptyNamesAndLowerFormatBound, TestSize.Level1)
{
    AudioParamsInfo params { 48000, 2, static_cast<AudioPcmFormat>(-1), 0, 1, 0 };
    EXPECT_EQ(OH_AudioDdk_SetConfigParams(dev_, &params), AUDIO_DDK_INVALID_PARAMETER);
    EXPECT_CALL(*mockDdk_, GetClockSources(_, _))
        .WillOnce(testing::DoAll(testing::SetArgReferee<1>(std::vector<Hdi::AudioClockSourceInfo>(33)), Return(0)));
    AudioClockSourceInfo clocks[33] {};
    clocks[32].clockId = 99;
    uint32_t arrayCount13 = static_cast<uint32_t>(std::size(clocks));
    EXPECT_EQ(OH_AudioDdk_GetClockSources(dev_, clocks, &arrayCount13), AUDIO_DDK_SUCCESS);
    EXPECT_EQ(clocks[0].clockName[0], '\0');
    EXPECT_EQ(clocks[32].clockId, 0);
}
HWTEST_F(AudioDdkTest, VendorOptionalOutputsAndZeroResponse, TestSize.Level1)
{
    uint8_t data[4] {};
    EXPECT_CALL(*mockDdk_, SendVendorRequest(_, _, _, _, _, _, _, _, _))
        .WillOnce(Return(AUDIO_DDK_IO_ERROR))
        .WillOnce(Return(0))
        .WillOnce(testing::DoAll(testing::SetArgReferee<8>(5U), Return(0)));
    EXPECT_EQ(OH_AudioDdk_SendVendorRequest(dev_, 0xC0, 0, 0, 0, data, 4, nullptr), AUDIO_DDK_IO_ERROR);
    EXPECT_EQ(OH_AudioDdk_SendVendorRequest(dev_, 0xC0, 0, 0, 0, data, 4, nullptr), 0);
    EXPECT_EQ(OH_AudioDdk_SendVendorRequest(dev_, 0xC0, 0, 0, 0, data, 4, nullptr), AUDIO_DDK_SERVICE_ERROR);
}

HWTEST_F(AudioDdkTest, ErrorDomainBoundaries, TestSize.Level1)
{
    EXPECT_FALSE(IsIpcFailure(0));
    EXPECT_FALSE(IsIpcFailure(AUDIO_DDK_NO_PERM));
    EXPECT_FALSE(IsIpcFailure(AUDIO_DDK_INVALID_PARAMETER));
    EXPECT_TRUE(IsIpcFailure(AUDIO_DDK_NOT_SUPPORTED + 1));
    EXPECT_TRUE(IsIpcFailure(AUDIO_DDK_SERVICE_ERROR));
}
HWTEST_F(AudioDdkTest, OpenValidatesBothAddressFieldsAndUnavailableConnection, TestSize.Level1)
{
    Audio_Device* opened = nullptr;
    EXPECT_CALL(*mockDdk_, Open(_, _, _))
        .WillOnce([](uint64_t, uint8_t, Hdi::AudioDdkDevice& d) {
            d.busNum = 1;
            return 0;
        })
        .WillOnce([](uint64_t, uint8_t, Hdi::AudioDdkDevice& d) {
            d.devAddr = 1;
            return 0;
        });
    EXPECT_CALL(*mockDdk_, Close(_)).Times(2).WillRepeatedly(Return(0));
    EXPECT_EQ(OH_AudioDdk_Open(0, 0, &opened), AUDIO_DDK_SERVICE_ERROR);
    EXPECT_EQ(OH_AudioDdk_Open(0, 0, &opened), AUDIO_DDK_SERVICE_ERROR);
    g_connection->remoteDied = true;
    EXPECT_EQ(OH_AudioDdk_Open(0, 0, &opened), AUDIO_DDK_SERVICE_ERROR);
    g_connection->remoteDied = false;
    g_ddk = nullptr;
    EXPECT_EQ(OH_AudioDdk_Close(&dev_), AUDIO_DDK_INIT_ERROR);
}
HWTEST_F(AudioDdkTest, DrainAndFlushOtherDirections, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, Drain(_, 0)).WillOnce(Return(0));
    EXPECT_CALL(*mockDdk_, Flush(_, 1)).WillOnce(Return(0));
    EXPECT_EQ(OH_AudioDdk_Drain(dev_, 0), 0);
    EXPECT_EQ(OH_AudioDdk_Flush(dev_, 1), 0);
}
HWTEST_F(AudioDdkTest, DeathRecipientChecksRemoteIdentityAndRemovesRegistration, TestSize.Level1)
{
    OHOS::sptr<OHOS::IRemoteObject> remote = new OHOS::IPCObjectStub();
    OHOS::sptr<OHOS::IRemoteObject> other = new OHOS::IPCObjectStub();
    OHOS::sptr<AudioDdkDeathRecipient> recipient = new AudioDdkDeathRecipient(g_connection);
    g_connection->registration.remote = remote;
    RemoveDeathRecipient(g_connection->registration);
    g_connection->registration.recipient = recipient;
    recipient->OnRemoteDied(OHOS::wptr<OHOS::IRemoteObject>(other));
    EXPECT_FALSE(g_connection->remoteDied);
    recipient->OnRemoteDied(OHOS::wptr<OHOS::IRemoteObject>(remote));
    EXPECT_TRUE(g_connection->remoteDied);
    EXPECT_EQ(g_connection->registration.remote, nullptr);
}


} // 结束测试命名空间。

// 本地回调模式统一使用无远端对象的启动入口。
HWTEST_F(AudioDdkTest, LocalCallbackUsesReadStart, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, StartCaptureRead(_)).WillOnce(Return(AUDIO_DDK_IO_ERROR));
    EXPECT_EQ(OH_AudioDdk_StartCapture(dev_, CaptureData, CaptureError), AUDIO_DDK_IO_ERROR);
}

HWTEST_F(AudioDdkTest, LocalCallbackDataThenSingleError, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, StartCaptureRead(_)).WillOnce(Return(0));
    EXPECT_CALL(*mockDdk_, ReadCaptureWait(_, _, false, _, _, _, _, _))
        .WillOnce([](const Hdi::AudioDdkDevice&, uint32_t, bool, uint64_t gen,
            std::vector<uint8_t>& data, bool& overflow, uint32_t& state, uint64_t& next) {
            data = {1, 2, 3, 4}; overflow = true; state = 0; next = gen; return 0;
        }).WillOnce(Return(AUDIO_DDK_IO_ERROR));
    ASSERT_EQ(OH_AudioDdk_StartCapture(dev_, CaptureData, CaptureError), 0);
    dev_->capture.FinishStop();
    EXPECT_EQ(g_captureData, (std::vector<uint8_t>{1, 2, 3, 4}));
    EXPECT_TRUE(g_captureOverflow);
    EXPECT_EQ(g_captureError, AUDIO_DDK_IO_ERROR);
}

HWTEST_F(AudioDdkTest, LocalCallbackStopPreservesReadBatchForDrain, TestSize.Level1)
{
    std::promise<void> entered;
    std::promise<void> stopped;
    auto release = stopped.get_future().share();
    EXPECT_CALL(*mockDdk_, StartCaptureRead(_)).WillOnce(Return(0));
    EXPECT_CALL(*mockDdk_, ReadCaptureWait(_, _, false, _, _, _, _, _))
        .WillOnce([&](const Hdi::AudioDdkDevice&, uint32_t, bool, uint64_t gen,
            std::vector<uint8_t>& data, bool& overflow, uint32_t& state, uint64_t& next) {
            entered.set_value(); release.wait();
            data = {5, 6, 7, 8}; overflow = true; state = 0; next = gen; return 0;
        });
    EXPECT_CALL(*mockDdk_, StopCapture(_)).WillOnce([&](const Hdi::AudioDdkDevice&) {
        stopped.set_value(); return 0;
    });
    ASSERT_EQ(OH_AudioDdk_StartCapture(dev_, CaptureData, CaptureError), 0);
    ASSERT_EQ(entered.get_future().wait_for(std::chrono::seconds(2)), std::future_status::ready);
    EXPECT_EQ(OH_AudioDdk_StopCapture(dev_), 0);
    EXPECT_TRUE(g_captureData.empty());
    EXPECT_EQ(g_captureError, 0);
    EXPECT_CALL(*mockDdk_, Drain(_, 1)).WillOnce(Return(0));
    EXPECT_CALL(*mockDdk_, ReadCaptureWait(_, _, true, _, _, _, _, _))
        .WillOnce([](const Hdi::AudioDdkDevice&, uint32_t, bool, uint64_t gen,
            std::vector<uint8_t>& data, bool&, uint32_t& state, uint64_t& next) {
            data.clear(); state = 1; next = gen; return 0;
        });
    EXPECT_EQ(OH_AudioDdk_Drain(dev_, 1), 0);
    EXPECT_EQ(g_captureData, (std::vector<uint8_t>{5, 6, 7, 8}));
    EXPECT_TRUE(g_captureOverflow);
}

HWTEST_F(AudioDdkTest, LocalCallbackFlushDiscardsInflightBatchAndContinues, TestSize.Level1)
{
    std::promise<void> entered;
    std::promise<void> flushed;
    auto release = flushed.get_future().share();
    EXPECT_CALL(*mockDdk_, StartCaptureRead(_)).WillOnce(Return(0));
    EXPECT_CALL(*mockDdk_, Flush(_, 1)).WillOnce([&](const Hdi::AudioDdkDevice&, uint8_t) {
        flushed.set_value(); return 0;
    });
    EXPECT_CALL(*mockDdk_, ReadCaptureWait(_, _, false, _, _, _, _, _))
        .WillOnce([&](const Hdi::AudioDdkDevice&, uint32_t, bool, uint64_t,
            std::vector<uint8_t>& data, bool& overflow, uint32_t& state, uint64_t& next) {
            entered.set_value(); release.wait(); data = {1, 1, 1, 1};
            overflow = true; state = 0; next = 1; return 0;
        }).WillOnce([](const Hdi::AudioDdkDevice&, uint32_t, bool, uint64_t gen,
            std::vector<uint8_t>& data, bool& overflow, uint32_t& state, uint64_t& next) {
            data = {9, 8, 7, 6}; overflow = false; state = 0; next = gen; return 0;
        }).WillOnce(Return(AUDIO_DDK_IO_ERROR));
    ASSERT_EQ(OH_AudioDdk_StartCapture(dev_, CaptureData, CaptureError), 0);
    ASSERT_EQ(entered.get_future().wait_for(std::chrono::seconds(2)), std::future_status::ready);
    EXPECT_EQ(OH_AudioDdk_Flush(dev_, 1), 0);
    dev_->capture.FinishStop();
    EXPECT_EQ(g_captureData, (std::vector<uint8_t>{9, 8, 7, 6}));
    EXPECT_FALSE(g_captureOverflow);
}

HWTEST_F(AudioDdkTest, LocalCallbackCloseWakesReadAndClearsHandle, TestSize.Level1)
{
    std::promise<void> entered;
    std::promise<void> closed;
    auto release = closed.get_future().share();
    EXPECT_CALL(*mockDdk_, StartCaptureRead(_)).WillOnce(Return(0));
    EXPECT_CALL(*mockDdk_, ReadCaptureWait(_, _, false, _, _, _, _, _))
        .WillOnce([&](const Hdi::AudioDdkDevice&, uint32_t, bool, uint64_t gen,
            std::vector<uint8_t>& data, bool&, uint32_t& state, uint64_t& next) {
            entered.set_value(); release.wait(); data.clear(); state = 1; next = gen; return 0;
        });
    EXPECT_CALL(*mockDdk_, Close(_)).WillOnce([&](const Hdi::AudioDdkDevice&) {
        closed.set_value(); return 0;
    });
    ASSERT_EQ(OH_AudioDdk_StartCapture(dev_, CaptureData, CaptureError), 0);
    ASSERT_EQ(entered.get_future().wait_for(std::chrono::seconds(2)), std::future_status::ready);
    EXPECT_EQ(OH_AudioDdk_Close(&dev_), 0);
    EXPECT_EQ(dev_, nullptr);
    EXPECT_TRUE(g_captureData.empty());
    EXPECT_EQ(g_captureError, 0);
}

HWTEST_F(AudioDdkTest, StoppedPendingPrecedesPublicReadAndSurvivesFailedStart, TestSize.Level1)
{
    std::promise<void> entered;
    std::promise<void> stopped;
    auto release = stopped.get_future().share();
    EXPECT_CALL(*mockDdk_, StartCaptureRead(_)).WillOnce(Return(0)).WillOnce(Return(AUDIO_DDK_IO_ERROR));
    EXPECT_CALL(*mockDdk_, ReadCaptureWait(_, _, false, _, _, _, _, _))
        .WillOnce([&](const Hdi::AudioDdkDevice&, uint32_t, bool, uint64_t gen,
            std::vector<uint8_t>& data, bool& overflow, uint32_t& state, uint64_t& next) {
            entered.set_value(); release.wait(); data = {1, 2, 3, 4, 5, 6, 7, 8};
            overflow = true; state = 0; next = gen; return 0;
        });
    EXPECT_CALL(*mockDdk_, StopCapture(_)).WillOnce([&](const Hdi::AudioDdkDevice&) {
        stopped.set_value(); return 0;
    });
    dev_->capture.SetFrameBytes(4);
    ASSERT_EQ(OH_AudioDdk_StartCapture(dev_, CaptureData, CaptureError), 0);
    ASSERT_EQ(entered.get_future().wait_for(std::chrono::seconds(2)), std::future_status::ready);
    ASSERT_EQ(OH_AudioDdk_StopCapture(dev_), 0);
    EXPECT_EQ(OH_AudioDdk_StartCapture(dev_, nullptr, nullptr), AUDIO_DDK_IO_ERROR);
    uint8_t bytes[8] = {};
    uint32_t actual = 99;
    bool overflow = true;
    EXPECT_CALL(*mockDdk_, Read(_, _, _, _, _)).Times(0);
    EXPECT_EQ(OH_AudioDdk_Read(dev_, bytes, 3, &actual, &overflow), 0);
    EXPECT_EQ(actual, 0U);
    EXPECT_FALSE(overflow);
    EXPECT_EQ(OH_AudioDdk_Read(dev_, bytes, 4, &actual, &overflow), 0);
    EXPECT_EQ(actual, 4U);
    EXPECT_TRUE(overflow);
    EXPECT_EQ(bytes[0], 1);
    EXPECT_CALL(*mockDdk_, Drain(_, 1)).WillOnce(Return(0));
    EXPECT_CALL(*mockDdk_, ReadCaptureWait(_, _, true, _, _, _, _, _))
        .WillOnce([](const Hdi::AudioDdkDevice&, uint32_t, bool, uint64_t gen,
            std::vector<uint8_t>& data, bool&, uint32_t& state, uint64_t& next) {
            data.clear(); state = 1; next = gen; return 0;
        });
    EXPECT_EQ(OH_AudioDdk_Drain(dev_, 1), 0);
    EXPECT_EQ(g_captureData, (std::vector<uint8_t>{5, 6, 7, 8}));
    EXPECT_FALSE(g_captureOverflow);
}

HWTEST_F(AudioDdkTest, ExplicitHandleAllocationFailuresPreserveCallerState, TestSize.Level1)
{
    g_failNextNothrowAllocation = true;
    EXPECT_EQ(NewAudioDevice(), nullptr);
    Audio_Device* opened = nullptr;
    g_failNextNothrowAllocation = true;
    EXPECT_EQ(OH_AudioDdk_Open(0, 0, &opened), AUDIO_DDK_MEMORY_ERROR);
    EXPECT_EQ(opened, nullptr);
}

HWTEST_F(AudioDdkTest, PcmPrefixBoundaries, TestSize.Level1)
{
    EXPECT_EQ(GetPcmPrefix(nullptr, 1).digest, 0U);
    std::vector<uint8_t> pcm(65, 0);
    pcm[64] = 1;
    auto prefix = GetPcmPrefix(pcm.data(), pcm.size());
    EXPECT_EQ(prefix.nonzero, 0U);
    EXPECT_EQ(prefix.hex[48], '\0');
    EXPECT_EQ(prefix.digest, UpdatePcmDigest(2166136261U, pcm.data(), 64));
}

HWTEST_F(AudioDdkTest, InternalContinueDoesNotInvokeApplicationCallbacks, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, StartCaptureRead(_)).WillOnce(Return(0));
    EXPECT_CALL(*mockDdk_, ReadCaptureWait(_, _, false, _, _, _, _, _))
        .WillOnce([](const Hdi::AudioDdkDevice&, uint32_t, bool, uint64_t gen,
            std::vector<uint8_t>& data, bool&, uint32_t& state, uint64_t& next) {
            data.clear(); state = Hdi::CAPTURE_READ_CONTINUE; next = gen; return 0;
        }).WillOnce([](const Hdi::AudioDdkDevice&, uint32_t, bool, uint64_t gen,
            std::vector<uint8_t>& data, bool&, uint32_t& state, uint64_t& next) {
            EXPECT_TRUE(g_captureData.empty());
            EXPECT_EQ(g_captureError, 0);
            data = {4, 3, 2, 1}; state = Hdi::CAPTURE_READ_DATA; next = gen; return 0;
        }).WillOnce(Return(AUDIO_DDK_IO_ERROR));
    ASSERT_EQ(OH_AudioDdk_StartCapture(dev_, CaptureData, CaptureError), 0);
    dev_->capture.FinishStop();
    EXPECT_EQ(g_captureData, (std::vector<uint8_t>{4, 3, 2, 1}));
    EXPECT_EQ(g_captureError, AUDIO_DDK_IO_ERROR);
}
HWTEST_F(AudioDdkTest, ListCapacityReportsRequiredWithoutWriting, TestSize.Level1)
{
    std::vector<Hdi::AudioParamsInfo> reply(33);
    for (size_t i = 0; i < reply.size(); ++i) reply[i].sampleRate = 8000 + i;
    EXPECT_CALL(*mockDdk_, GetParams(_, _))
        .WillRepeatedly(testing::DoAll(testing::SetArgReferee<1>(reply), Return(AUDIO_DDK_SUCCESS)));
    uint32_t count = 0;
    EXPECT_EQ(OH_AudioDdk_GetConfigParamsList(dev_, nullptr, &count), AUDIO_DDK_SUCCESS);
    ASSERT_EQ(count, 33U);
    AudioParamsInfo small[2]{};
    small[0].sampleRate = 123;
    small[1].sampleRate = 456;
    count = 1;
    EXPECT_EQ(OH_AudioDdk_GetConfigParamsList(dev_, small, &count), AUDIO_DDK_BUFFER_TOO_SMALL);
    EXPECT_EQ(count, 33U);
    EXPECT_EQ(small[0].sampleRate, 123U);
    EXPECT_EQ(small[1].sampleRate, 456U);
    AudioParamsInfo exact[34]{};
    exact[33].sampleRate = 999;
    count = 33;
    EXPECT_EQ(OH_AudioDdk_GetConfigParamsList(dev_, exact, &count), AUDIO_DDK_SUCCESS);
    EXPECT_EQ(count, 33U);
    EXPECT_EQ(exact[32].sampleRate, 8032U);
    EXPECT_EQ(exact[33].sampleRate, 999U);
}
HWTEST_F(AudioDdkTest, ClockCapacityAndFailureKeepOutputUntouched, TestSize.Level1)
{
    std::vector<Hdi::AudioClockSourceInfo> reply(33);
    reply[32].clockId = 33;
    EXPECT_CALL(*mockDdk_, GetClockSources(_, _))
        .WillOnce(testing::DoAll(testing::SetArgReferee<1>(reply), Return(AUDIO_DDK_SUCCESS)))
        .WillOnce(testing::DoAll(testing::SetArgReferee<1>(reply), Return(AUDIO_DDK_SUCCESS)))
        .WillOnce(testing::DoAll(testing::SetArgReferee<1>(reply), Return(AUDIO_DDK_SUCCESS)))
        .WillOnce(Return(AUDIO_DDK_IO_ERROR));
    uint32_t count = 0;
    EXPECT_EQ(OH_AudioDdk_GetClockSources(dev_, nullptr, &count), AUDIO_DDK_SUCCESS);
    EXPECT_EQ(count, 33U);
    AudioClockSourceInfo small[2]{};
    small[0].clockId = 99;
    count = 1;
    EXPECT_EQ(OH_AudioDdk_GetClockSources(dev_, small, &count), AUDIO_DDK_BUFFER_TOO_SMALL);
    EXPECT_EQ(count, 33U);
    EXPECT_EQ(small[0].clockId, 99);
    AudioClockSourceInfo exact[34]{};
    exact[33].clockId = 77;
    count = 33;
    EXPECT_EQ(OH_AudioDdk_GetClockSources(dev_, exact, &count), AUDIO_DDK_SUCCESS);
    EXPECT_EQ(exact[32].clockId, 33);
    EXPECT_EQ(exact[33].clockId, 77);
    count = 1;
    EXPECT_EQ(OH_AudioDdk_GetClockSources(dev_, small, &count), AUDIO_DDK_IO_ERROR);
    EXPECT_EQ(count, 1U);
    EXPECT_EQ(small[0].clockId, 99);
}

HWTEST_F(AudioDdkTest, ThreadCreationFailureReturnsCodeBeforeStartingService, TestSize.Level1)
{
    EXPECT_CALL(*mockDdk_, StartCaptureRead(_)).Times(0);
    for (int error : {ENOMEM, EAGAIN, EPERM}) {
        g_threadCreateError = error;
        EXPECT_EQ(OH_AudioDdk_StartCapture(dev_, CaptureData, CaptureError),
            error == ENOMEM ? AUDIO_DDK_MEMORY_ERROR : AUDIO_DDK_IO_ERROR);
    }
    g_threadCreateError = 0;
}

HWTEST_F(AudioDdkTest, EmptyListsAndInvalidCountsDoNotWriteArrays, TestSize.Level1)
{
    AudioParamsInfo params{};
    params.sampleRate = 123;
    AudioClockSourceInfo clock{};
    clock.clockId = 99;
    uint32_t count = 1;
    EXPECT_EQ(OH_AudioDdk_GetConfigParamsList(dev_, &params, nullptr), AUDIO_DDK_INVALID_PARAMETER);
    EXPECT_EQ(OH_AudioDdk_GetClockSources(dev_, &clock, nullptr), AUDIO_DDK_INVALID_PARAMETER);
    EXPECT_EQ(OH_AudioDdk_GetConfigParamsList(dev_, nullptr, &count), AUDIO_DDK_INVALID_PARAMETER);
    EXPECT_EQ(OH_AudioDdk_GetClockSources(dev_, nullptr, &count), AUDIO_DDK_INVALID_PARAMETER);
    EXPECT_EQ(count, 1U);
    EXPECT_CALL(*mockDdk_, GetParams(_, _)).WillOnce(Return(AUDIO_DDK_SUCCESS));
    EXPECT_CALL(*mockDdk_, GetClockSources(_, _)).WillOnce(Return(AUDIO_DDK_SUCCESS));
    EXPECT_EQ(OH_AudioDdk_GetConfigParamsList(dev_, &params, &count), AUDIO_DDK_SUCCESS);
    EXPECT_EQ(count, 0U);
    EXPECT_EQ(params.sampleRate, 123U);
    count = 1;
    EXPECT_EQ(OH_AudioDdk_GetClockSources(dev_, &clock, &count), AUDIO_DDK_SUCCESS);
    EXPECT_EQ(count, 0U);
    EXPECT_EQ(clock.clockId, 99);
}
