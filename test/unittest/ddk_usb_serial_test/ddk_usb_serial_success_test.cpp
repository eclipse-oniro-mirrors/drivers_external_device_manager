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

/*
 * Happy-path mock tests for the USB-Serial DDK: the injected gmock
 * IUsbSerialDdk returns SUCCESS with controlled data, so the data-plane of
 * usb_serial_ddk_api.cpp (handle assembly, data transfer, parameter passing,
 * buffer clamping) is verified without any real serial device.
 */

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <vector>

#include "usb_serial_api.h"
#include "v1_0/iusb_serial_ddk.h"

using namespace std;
using namespace testing::ext;
using namespace OHOS::HDI::Usb::UsbSerialDdk::V1_0;

void SetDdk(OHOS::sptr<IUsbSerialDdk>&);

namespace {
constexpr int TEST_TIMES = 1;
constexpr uint64_t TEST_DEVICE_ID = (6ULL << 32) | 2;
constexpr uint8_t TEST_INTERFACE_INDEX = 0;
constexpr uint32_t TEST_BAUDRATE = 115200;
constexpr int32_t TEST_TIMEOUT = 100;
constexpr uint32_t MAX_BUFFER_SIZE = 4096;
// argument index of the out parameter in the HDI calls (Read buff / Write bytesWritten)
constexpr int OUT_PARAM_ARG_INDEX = 2;

class MockUsbSerialDdk : public IUsbSerialDdk {
public:
    MOCK_METHOD(int, Init, (), (override));
    MOCK_METHOD(int, Release, (), (override));
    MOCK_METHOD(int, Open, (uint64_t deviceId, uint64_t interfaceIndex, UsbSerialDeviceHandle& dev), (override));
    MOCK_METHOD(int, Close, (const UsbSerialDeviceHandle& dev), (override));
    MOCK_METHOD(int, Read, (const UsbSerialDeviceHandle& dev, uint32_t bufferSize, vector<uint8_t>& buff), (override));
    MOCK_METHOD(int, Write, (const UsbSerialDeviceHandle& dev, const vector<uint8_t>& buff,
        uint32_t& bytesWritten), (override));
    MOCK_METHOD(int, SetBaudRate, (const UsbSerialDeviceHandle& dev, uint32_t baudRate), (override));
    MOCK_METHOD(int, SetParams, (const UsbSerialDeviceHandle& dev, const UsbSerialParams& params), (override));
    MOCK_METHOD(int, SetTimeout, (const UsbSerialDeviceHandle& dev, int32_t timeout), (override));
    MOCK_METHOD(int, SetFlowControl, (const UsbSerialDeviceHandle& dev, UsbSerialFlowControl flowControl), (override));
    MOCK_METHOD(int, Flush, (const UsbSerialDeviceHandle& dev), (override));
    MOCK_METHOD(int, FlushInput, (const UsbSerialDeviceHandle& dev), (override));
    MOCK_METHOD(int, FlushOutput, (const UsbSerialDeviceHandle& dev), (override));
};

class UsbSerialSuccessTest : public testing::Test {
protected:
    void TearDown() override
    {
        OHOS::sptr<IUsbSerialDdk> nullDdk = nullptr;
        SetDdk(nullDdk);
    }

    // open a device whose mock HDI Open returns success
    UsbSerial_Device *OpenSuccessDevice(const OHOS::sptr<MockUsbSerialDdk> &mockDdk)
    {
        EXPECT_CALL(*mockDdk, Open(TEST_DEVICE_ID, TEST_INTERFACE_INDEX, testing::_))
            .Times(TEST_TIMES)
            .WillOnce(testing::Return(0));
        UsbSerial_Device *dev = nullptr;
        if (OH_UsbSerial_Open(TEST_DEVICE_ID, TEST_INTERFACE_INDEX, &dev) != USB_SERIAL_DDK_SUCCESS) {
            return nullptr;
        }
        return dev;
    }
};
} // namespace

/*
 * NOTE: OH_UsbSerial_Init is intentionally NOT tested here: it bypasses the
 * SetDdk seam (it always resolves the real HDI service), so calling it in a
 * mock test would touch the real service and pollute the global lifecycle
 * state. The Init/Release state machine is covered by the mock-based lifecycle
 * cases in ddk_usb_serial_test.cpp.
 */

HWTEST_F(UsbSerialSuccessTest, OpenCloseCycle001, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockUsbSerialDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    auto ddk = OHOS::sptr<IUsbSerialDdk>(mockDdk);
    SetDdk(ddk);

    UsbSerial_Device *dev = OpenSuccessDevice(mockDdk);
    ASSERT_NE(dev, nullptr);

    EXPECT_CALL(*mockDdk, Close(testing::_)).Times(TEST_TIMES).WillOnce(testing::Return(0));
    ASSERT_EQ(OH_UsbSerial_Close(&dev), USB_SERIAL_DDK_SUCCESS);
    EXPECT_EQ(dev, nullptr);
}

HWTEST_F(UsbSerialSuccessTest, ReadDataTransfer001, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockUsbSerialDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    auto ddk = OHOS::sptr<IUsbSerialDdk>(mockDdk);
    SetDdk(ddk);
    UsbSerial_Device *dev = OpenSuccessDevice(mockDdk);
    ASSERT_NE(dev, nullptr);

    const std::vector<uint8_t> mockData = {0x11, 0x22, 0x33, 0x44};
    EXPECT_CALL(*mockDdk, Read(testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::DoAll(testing::SetArgReferee<OUT_PARAM_ARG_INDEX>(mockData), testing::Return(0)));

    uint8_t buff[16] = {0};
    uint32_t bytesRead = 0;
    ASSERT_EQ(OH_UsbSerial_Read(dev, buff, sizeof(buff), &bytesRead), USB_SERIAL_DDK_SUCCESS);
    EXPECT_EQ(bytesRead, mockData.size());
    EXPECT_EQ(buff[0], 0x11);
    EXPECT_EQ(buff[1], 0x22);
    EXPECT_EQ(buff[2], 0x33);
    EXPECT_EQ(buff[3], 0x44);

    EXPECT_CALL(*mockDdk, Close(testing::_)).Times(TEST_TIMES).WillOnce(testing::Return(0));
    ASSERT_EQ(OH_UsbSerial_Close(&dev), USB_SERIAL_DDK_SUCCESS);
}

HWTEST_F(UsbSerialSuccessTest, ReadEmptyData001, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockUsbSerialDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    auto ddk = OHOS::sptr<IUsbSerialDdk>(mockDdk);
    SetDdk(ddk);
    UsbSerial_Device *dev = OpenSuccessDevice(mockDdk);
    ASSERT_NE(dev, nullptr);

    const std::vector<uint8_t> emptyData;
    EXPECT_CALL(*mockDdk, Read(testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::DoAll(testing::SetArgReferee<OUT_PARAM_ARG_INDEX>(emptyData), testing::Return(0)));

    uint8_t buff[16] = {0};
    uint32_t bytesRead = 0xFF;
    ASSERT_EQ(OH_UsbSerial_Read(dev, buff, sizeof(buff), &bytesRead), USB_SERIAL_DDK_SUCCESS);
    EXPECT_EQ(bytesRead, static_cast<uint32_t>(0));

    EXPECT_CALL(*mockDdk, Close(testing::_)).Times(TEST_TIMES).WillOnce(testing::Return(0));
    ASSERT_EQ(OH_UsbSerial_Close(&dev), USB_SERIAL_DDK_SUCCESS);
}

HWTEST_F(UsbSerialSuccessTest, ReadBufferClamped001, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockUsbSerialDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    auto ddk = OHOS::sptr<IUsbSerialDdk>(mockDdk);
    SetDdk(ddk);
    UsbSerial_Device *dev = OpenSuccessDevice(mockDdk);
    ASSERT_NE(dev, nullptr);

    // bufferSize exceeds MAX_BUFFER_SIZE: the framework must clamp it to MAX_BUFFER_SIZE
    const std::vector<uint8_t> clampedData = {0xAA};
    EXPECT_CALL(*mockDdk, Read(testing::_, MAX_BUFFER_SIZE, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::DoAll(testing::SetArgReferee<OUT_PARAM_ARG_INDEX>(clampedData), testing::Return(0)));

    std::vector<uint8_t> bigBuff(MAX_BUFFER_SIZE + 16, 0);
    uint32_t bytesRead = 0;
    ASSERT_EQ(OH_UsbSerial_Read(dev, bigBuff.data(), bigBuff.size(), &bytesRead), USB_SERIAL_DDK_SUCCESS);
    EXPECT_EQ(bytesRead, static_cast<uint32_t>(1));
    EXPECT_EQ(bigBuff[0], 0xAA);

    EXPECT_CALL(*mockDdk, Close(testing::_)).Times(TEST_TIMES).WillOnce(testing::Return(0));
    ASSERT_EQ(OH_UsbSerial_Close(&dev), USB_SERIAL_DDK_SUCCESS);
}

HWTEST_F(UsbSerialSuccessTest, WriteDataTransfer001, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockUsbSerialDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    auto ddk = OHOS::sptr<IUsbSerialDdk>(mockDdk);
    SetDdk(ddk);
    UsbSerial_Device *dev = OpenSuccessDevice(mockDdk);
    ASSERT_NE(dev, nullptr);

    const uint8_t data[5] = {0x55, 0x66, 0x77, 0x88, 0x99};
    uint32_t bytesWritten = 0;
    EXPECT_CALL(*mockDdk, Write(testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::DoAll(testing::SetArgReferee<OUT_PARAM_ARG_INDEX>(uint32_t(5)), testing::Return(0)));
    ASSERT_EQ(OH_UsbSerial_Write(dev, const_cast<uint8_t *>(data), sizeof(data), &bytesWritten),
        USB_SERIAL_DDK_SUCCESS);
    EXPECT_EQ(bytesWritten, static_cast<uint32_t>(5));

    EXPECT_CALL(*mockDdk, Close(testing::_)).Times(TEST_TIMES).WillOnce(testing::Return(0));
    ASSERT_EQ(OH_UsbSerial_Close(&dev), USB_SERIAL_DDK_SUCCESS);
}

HWTEST_F(UsbSerialSuccessTest, SetBaudRateSuccess001, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockUsbSerialDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    auto ddk = OHOS::sptr<IUsbSerialDdk>(mockDdk);
    SetDdk(ddk);
    UsbSerial_Device *dev = OpenSuccessDevice(mockDdk);
    ASSERT_NE(dev, nullptr);

    EXPECT_CALL(*mockDdk, SetBaudRate(testing::_, TEST_BAUDRATE)).Times(TEST_TIMES).WillOnce(testing::Return(0));
    ASSERT_EQ(OH_UsbSerial_SetBaudRate(dev, TEST_BAUDRATE), USB_SERIAL_DDK_SUCCESS);

    EXPECT_CALL(*mockDdk, Close(testing::_)).Times(TEST_TIMES).WillOnce(testing::Return(0));
    ASSERT_EQ(OH_UsbSerial_Close(&dev), USB_SERIAL_DDK_SUCCESS);
}

HWTEST_F(UsbSerialSuccessTest, SetParamsSuccess001, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockUsbSerialDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    auto ddk = OHOS::sptr<IUsbSerialDdk>(mockDdk);
    SetDdk(ddk);
    UsbSerial_Device *dev = OpenSuccessDevice(mockDdk);
    ASSERT_NE(dev, nullptr);

    UsbSerial_Params params = {};
    params.baudRate = TEST_BAUDRATE;
    params.nDataBits = 8;
    params.nStopBits = 1;
    params.parity = 0;
    EXPECT_CALL(*mockDdk, SetParams(testing::_, testing::_)).Times(TEST_TIMES).WillOnce(testing::Return(0));
    ASSERT_EQ(OH_UsbSerial_SetParams(dev, &params), USB_SERIAL_DDK_SUCCESS);

    EXPECT_CALL(*mockDdk, Close(testing::_)).Times(TEST_TIMES).WillOnce(testing::Return(0));
    ASSERT_EQ(OH_UsbSerial_Close(&dev), USB_SERIAL_DDK_SUCCESS);
}

HWTEST_F(UsbSerialSuccessTest, SetTimeoutSuccess001, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockUsbSerialDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    auto ddk = OHOS::sptr<IUsbSerialDdk>(mockDdk);
    SetDdk(ddk);
    UsbSerial_Device *dev = OpenSuccessDevice(mockDdk);
    ASSERT_NE(dev, nullptr);

    EXPECT_CALL(*mockDdk, SetTimeout(testing::_, TEST_TIMEOUT)).Times(TEST_TIMES).WillOnce(testing::Return(0));
    ASSERT_EQ(OH_UsbSerial_SetTimeout(dev, TEST_TIMEOUT), USB_SERIAL_DDK_SUCCESS);

    EXPECT_CALL(*mockDdk, Close(testing::_)).Times(TEST_TIMES).WillOnce(testing::Return(0));
    ASSERT_EQ(OH_UsbSerial_Close(&dev), USB_SERIAL_DDK_SUCCESS);
}

HWTEST_F(UsbSerialSuccessTest, SetFlowControlSuccess001, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockUsbSerialDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    auto ddk = OHOS::sptr<IUsbSerialDdk>(mockDdk);
    SetDdk(ddk);
    UsbSerial_Device *dev = OpenSuccessDevice(mockDdk);
    ASSERT_NE(dev, nullptr);

    EXPECT_CALL(*mockDdk, SetFlowControl(testing::_, testing::_)).Times(TEST_TIMES).WillOnce(testing::Return(0));
    ASSERT_EQ(OH_UsbSerial_SetFlowControl(dev, ::USB_SERIAL_NO_FLOW_CONTROL), USB_SERIAL_DDK_SUCCESS);

    EXPECT_CALL(*mockDdk, Close(testing::_)).Times(TEST_TIMES).WillOnce(testing::Return(0));
    ASSERT_EQ(OH_UsbSerial_Close(&dev), USB_SERIAL_DDK_SUCCESS);
}

HWTEST_F(UsbSerialSuccessTest, FlushSuccess001, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockUsbSerialDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    auto ddk = OHOS::sptr<IUsbSerialDdk>(mockDdk);
    SetDdk(ddk);
    UsbSerial_Device *dev = OpenSuccessDevice(mockDdk);
    ASSERT_NE(dev, nullptr);

    EXPECT_CALL(*mockDdk, Flush(testing::_)).Times(TEST_TIMES).WillOnce(testing::Return(0));
    ASSERT_EQ(OH_UsbSerial_Flush(dev), USB_SERIAL_DDK_SUCCESS);

    EXPECT_CALL(*mockDdk, FlushInput(testing::_)).Times(TEST_TIMES).WillOnce(testing::Return(0));
    ASSERT_EQ(OH_UsbSerial_FlushInput(dev), USB_SERIAL_DDK_SUCCESS);

    EXPECT_CALL(*mockDdk, FlushOutput(testing::_)).Times(TEST_TIMES).WillOnce(testing::Return(0));
    ASSERT_EQ(OH_UsbSerial_FlushOutput(dev), USB_SERIAL_DDK_SUCCESS);

    EXPECT_CALL(*mockDdk, Close(testing::_)).Times(TEST_TIMES).WillOnce(testing::Return(0));
    ASSERT_EQ(OH_UsbSerial_Close(&dev), USB_SERIAL_DDK_SUCCESS);
}

