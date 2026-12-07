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

#include <string>
#include <vector>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <sys/mman.h>
#include <unistd.h>

#include "hdf_base.h"
#include "usb_ddk_api.h"
#include "usb_ddk_types.h"
#include "v1_1/iusb_ddk.h"

using namespace testing::ext;

namespace {

constexpr uint64_t TEST_DEVICE_ID = 1;
constexpr uint32_t TEST_BUFFER_SIZE = 64;
constexpr uint8_t USB_ENDPOINT_IN = 0x81;
constexpr uint8_t USB_ENDPOINT_OUT = 0x01;

class MockUsbDdk : public OHOS::HDI::Usb::Ddk::V1_1::IUsbDdk {
public:
    MOCK_METHOD(int32_t, Init, (), (override));
    MOCK_METHOD(int32_t, Release, (), (override));
    MOCK_METHOD(int32_t, GetDeviceDescriptor, (uint64_t deviceId, OHOS::HDI::Usb::Ddk::V1_0::UsbDeviceDescriptor &desc),
        (override));
    MOCK_METHOD(int32_t, GetConfigDescriptor,
        (uint64_t deviceId, uint8_t configIndex, std::vector<uint8_t> &configDesc), (override));
    MOCK_METHOD(
        int32_t, ClaimInterface, (uint64_t deviceId, uint8_t interfaceIndex, uint64_t &interfaceHandle), (override));
    MOCK_METHOD(int32_t, ReleaseInterface, (uint64_t interfaceHandle), (override));
    MOCK_METHOD(int32_t, SelectInterfaceSetting, (uint64_t interfaceHandle, uint8_t settingIndex), (override));
    MOCK_METHOD(int32_t, GetCurrentInterfaceSetting, (uint64_t interfaceHandle, uint8_t &settingIndex), (override));
    MOCK_METHOD(int32_t, SendControlReadRequest,
        (uint64_t interfaceHandle, const OHOS::HDI::Usb::Ddk::V1_0::UsbControlRequestSetup &setup, uint32_t timeout,
            std::vector<uint8_t> &data),
        (override));
    MOCK_METHOD(int32_t, SendControlWriteRequest,
        (uint64_t interfaceHandle, const OHOS::HDI::Usb::Ddk::V1_0::UsbControlRequestSetup &setup, uint32_t timeout,
            const std::vector<uint8_t> &data),
        (override));
    MOCK_METHOD(int32_t, SendPipeRequest,
        (const OHOS::HDI::Usb::Ddk::V1_0::UsbRequestPipe &pipe, uint32_t size, uint32_t offset, uint32_t length,
            uint32_t &transferedLength),
        (override));
    MOCK_METHOD(int32_t, SendPipeRequestWithAshmem,
        (const OHOS::HDI::Usb::Ddk::V1_0::UsbRequestPipe &pipe, const OHOS::HDI::Usb::Ddk::V1_0::UsbAshmem &ashmem,
            uint32_t &transferredLength),
        (override));
    MOCK_METHOD(int32_t, GetDeviceMemMapFd, (uint64_t deviceId, int &fd), (override));
    MOCK_METHOD(int32_t, GetDevices, (std::vector<uint64_t> & deviceIds), (override));
    MOCK_METHOD(
        int32_t, UpdateDriverInfo, (const OHOS::HDI::Usb::Ddk::V1_1::DriverAbilityInfo &driverInfo), (override));
    MOCK_METHOD(int32_t, RemoveDriverInfo, (const std::string &driverUid), (override));
};

} // namespace

static OHOS::sptr<MockUsbDdk> g_mockDdk = nullptr;

namespace OHOS::HDI::Usb::Ddk::V1_1 {
OHOS::sptr<IUsbDdk> IUsbDdk::Get(bool isStub)
{
    (void)isStub;
    return g_mockDdk;
}
} // namespace OHOS::HDI::Usb::Ddk::V1_1

namespace {

class UsbDdkRealServiceTest : public testing::Test {
protected:
    void SetUp() override
    {
        realDdk_ = OHOS::HDI::Usb::Ddk::V1_1::IUsbDdk::Get("usb_ddk_service", false);
        ASSERT_NE(realDdk_, nullptr);
        mockDdk_ = OHOS::sptr<MockUsbDdk>::MakeSptr();
        ASSERT_NE(mockDdk_, nullptr);
        ON_CALL(*mockDdk_, Init()).WillByDefault(testing::Invoke([this]() {
            return realDdk_->Init();
        }));
        ON_CALL(*mockDdk_, Release()).WillByDefault(testing::Invoke([this]() {
            return realDdk_->Release();
        }));
        g_mockDdk = mockDdk_;
    }

    void TearDown() override
    {
        OH_Usb_Release();
        g_mockDdk = nullptr;
        mockDdk_ = nullptr;
        realDdk_ = nullptr;
    }

    OHOS::sptr<OHOS::HDI::Usb::Ddk::V1_1::IUsbDdk> realDdk_ = nullptr;
    OHOS::sptr<MockUsbDdk> mockDdk_ = nullptr;
};

/*
 * @tc.name: CreateDeviceMemBufferNoPermTest
 * @tc.desc: Calls the real usb_ddk_service. The service rejects the request with HDF_ERR_NOPERM because the test
 *           process has no ohos.permission.ACCESS_DDK_USB, and the DDK layer translates it into USB_DDK_NO_PERM.
 */
HWTEST_F(UsbDdkRealServiceTest, CreateDeviceMemBufferNoPermTest, TestSize.Level1)
{
    ON_CALL(*mockDdk_, GetDeviceMemMapFd(testing::_, testing::_))
        .WillByDefault(testing::Invoke([this](uint64_t deviceId, int &fd) {
            return realDdk_->GetDeviceMemMapFd(deviceId, fd);
        }));

    ASSERT_EQ(OH_Usb_Init(), USB_DDK_NO_PERM);

    uint8_t *buffer = nullptr;
    ASSERT_EQ(OH_Usb_CreateDeviceMemBuffer(TEST_DEVICE_ID, TEST_BUFFER_SIZE, &buffer), USB_DDK_NO_PERM);
    ASSERT_EQ(buffer, nullptr);
}

/*
 * @tc.name: WritePipeNoPermTest
 * @tc.desc: Creates a local memfd buffer, then calls the real usb_ddk_service through SendPipeRequest. The service
 *           rejects the request with HDF_ERR_NOPERM, and the DDK layer translates it into USB_DDK_NO_PERM.
 */
HWTEST_F(UsbDdkRealServiceTest, WritePipeNoPermTest, TestSize.Level1)
{
    int memFd = memfd_create("usb_ddk_write_no_perm", 0);
    ASSERT_GE(memFd, 0);
    ON_CALL(*mockDdk_, GetDeviceMemMapFd(testing::_, testing::_))
        .WillByDefault(testing::Invoke([memFd](uint64_t, int &fd) {
            fd = memFd;
            return HDF_SUCCESS;
        }));
    ON_CALL(*mockDdk_, SendPipeRequest(testing::_, testing::_, testing::_, testing::_, testing::_))
        .WillByDefault(testing::Invoke([this](const OHOS::HDI::Usb::Ddk::V1_0::UsbRequestPipe &pipe, uint32_t size,
                                           uint32_t offset, uint32_t length, uint32_t &transferredLength) {
            return realDdk_->SendPipeRequest(pipe, size, offset, length, transferredLength);
        }));

    ASSERT_EQ(OH_Usb_Init(), USB_DDK_NO_PERM);

    uint8_t *buffer = nullptr;
    ASSERT_EQ(OH_Usb_CreateDeviceMemBuffer(TEST_DEVICE_ID, TEST_BUFFER_SIZE, &buffer), USB_DDK_SUCCESS);
    ASSERT_NE(buffer, nullptr);

    ::UsbRequestPipe pipe = {};
    pipe.endpoint = USB_ENDPOINT_OUT;
    uint32_t transferredLength = 0;
    ASSERT_EQ(
        OH_Usb_WritePipe(&pipe, buffer, TEST_BUFFER_SIZE, 0, TEST_BUFFER_SIZE, &transferredLength), USB_DDK_NO_PERM);

    ASSERT_EQ(OH_Usb_DestroyDeviceMemBuffer(&buffer), USB_DDK_SUCCESS);
    ASSERT_EQ(buffer, nullptr);
}

/*
 * @tc.name: ReadPipeNoPermTest
 * @tc.desc: Creates a local memfd buffer, then calls the real usb_ddk_service through SendPipeRequest. The service
 *           rejects the request with HDF_ERR_NOPERM, and the DDK layer translates it into USB_DDK_NO_PERM.
 */
HWTEST_F(UsbDdkRealServiceTest, ReadPipeNoPermTest, TestSize.Level1)
{
    int memFd = memfd_create("usb_ddk_read_no_perm", 0);
    ASSERT_GE(memFd, 0);
    ON_CALL(*mockDdk_, GetDeviceMemMapFd(testing::_, testing::_))
        .WillByDefault(testing::Invoke([memFd](uint64_t, int &fd) {
            fd = memFd;
            return HDF_SUCCESS;
        }));
    ON_CALL(*mockDdk_, SendPipeRequest(testing::_, testing::_, testing::_, testing::_, testing::_))
        .WillByDefault(testing::Invoke([this](const OHOS::HDI::Usb::Ddk::V1_0::UsbRequestPipe &pipe, uint32_t size,
                                           uint32_t offset, uint32_t length, uint32_t &transferredLength) {
            return realDdk_->SendPipeRequest(pipe, size, offset, length, transferredLength);
        }));

    ASSERT_EQ(OH_Usb_Init(), USB_DDK_NO_PERM);

    uint8_t *buffer = nullptr;
    ASSERT_EQ(OH_Usb_CreateDeviceMemBuffer(TEST_DEVICE_ID, TEST_BUFFER_SIZE, &buffer), USB_DDK_SUCCESS);
    ASSERT_NE(buffer, nullptr);

    ::UsbRequestPipe pipe = {};
    pipe.endpoint = USB_ENDPOINT_IN;
    uint32_t transferredLength = 0;
    ASSERT_EQ(
        OH_Usb_ReadPipe(&pipe, buffer, TEST_BUFFER_SIZE, 0, TEST_BUFFER_SIZE, &transferredLength), USB_DDK_NO_PERM);

    ASSERT_EQ(OH_Usb_DestroyDeviceMemBuffer(&buffer), USB_DDK_SUCCESS);
    ASSERT_EQ(buffer, nullptr);
}
} // namespace
