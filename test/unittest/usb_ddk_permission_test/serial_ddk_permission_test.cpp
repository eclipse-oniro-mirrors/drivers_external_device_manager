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

#include <cstdint>

#include <gtest/gtest.h>

#include "usb_serial_api.h"
#include "usb_serial_types.h"
#include "v1_0/iusb_serial_ddk.h"

using namespace testing::ext;

UsbSerial_Device *NewSerialDeviceHandle(void);
void DeleteUsbSerialDeviceHandle(UsbSerial_Device **dev);
void SetDdk(OHOS::sptr<OHOS::HDI::Usb::UsbSerialDdk::V1_0::IUsbSerialDdk> &ddk);

namespace {

constexpr uint64_t TEST_DEVICE_ID = 1;
constexpr uint8_t TEST_INTERFACE_INDEX = 0;
constexpr uint32_t TEST_BUFFER_SIZE = 64;

class SerialDdkPermissionTest : public testing::Test {
protected:
    void TearDown() override
    {
        OHOS::sptr<OHOS::HDI::Usb::UsbSerialDdk::V1_0::IUsbSerialDdk> nullDdk = nullptr;
        SetDdk(nullDdk);
    }
};

/*
 * @tc.name: InitNoPermTest
 * @tc.desc: Calls the real usb_serial_ddk_service. The service rejects the request with
 *           USB_SERIAL_DDK_NO_PERM because the test process has no
 *           ohos.permission.ACCESS_DDK_USB_SERIAL.
 */
HWTEST_F(SerialDdkPermissionTest, InitNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_UsbSerial_Init(), USB_SERIAL_DDK_NO_PERM);
}

/*
 * @tc.name: ReleaseNoPermTest
 * @tc.desc: Calls the real usb_serial_ddk_service. The service rejects the request with
 *           USB_SERIAL_DDK_NO_PERM because the test process has no
 *           ohos.permission.ACCESS_DDK_USB_SERIAL.
 */
HWTEST_F(SerialDdkPermissionTest, ReleaseNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_UsbSerial_Init(), USB_SERIAL_DDK_NO_PERM);
    ASSERT_EQ(OH_UsbSerial_Release(), USB_SERIAL_DDK_NO_PERM);
}

/*
 * @tc.name: OpenNoPermTest
 * @tc.desc: Calls the real usb_serial_ddk_service. The service rejects the request with
 *           USB_SERIAL_DDK_NO_PERM because the test process has no
 *           ohos.permission.ACCESS_DDK_USB_SERIAL.
 */
HWTEST_F(SerialDdkPermissionTest, OpenNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_UsbSerial_Init(), USB_SERIAL_DDK_NO_PERM);

    UsbSerial_Device *dev = nullptr;
    ASSERT_EQ(OH_UsbSerial_Open(TEST_DEVICE_ID, TEST_INTERFACE_INDEX, &dev), USB_SERIAL_DDK_NO_PERM);
    DeleteUsbSerialDeviceHandle(&dev);
    ASSERT_EQ(dev, nullptr);
}

/*
 * @tc.name: CloseNoPermTest
 * @tc.desc: Calls the real usb_serial_ddk_service. The service rejects the request with
 *           USB_SERIAL_DDK_NO_PERM because the test process has no
 *           ohos.permission.ACCESS_DDK_USB_SERIAL.
 */
HWTEST_F(SerialDdkPermissionTest, CloseNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_UsbSerial_Init(), USB_SERIAL_DDK_NO_PERM);

    UsbSerial_Device *dev = NewSerialDeviceHandle();
    ASSERT_NE(dev, nullptr);
    ASSERT_EQ(OH_UsbSerial_Close(&dev), USB_SERIAL_DDK_NO_PERM);
    ASSERT_EQ(dev, nullptr);
}

/*
 * @tc.name: ReadNoPermTest
 * @tc.desc: Calls the real usb_serial_ddk_service. The service rejects the request with
 *           USB_SERIAL_DDK_NO_PERM because the test process has no
 *           ohos.permission.ACCESS_DDK_USB_SERIAL.
 */
HWTEST_F(SerialDdkPermissionTest, ReadNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_UsbSerial_Init(), USB_SERIAL_DDK_NO_PERM);

    UsbSerial_Device *dev = NewSerialDeviceHandle();
    ASSERT_NE(dev, nullptr);
    uint8_t buffer[TEST_BUFFER_SIZE] = {};
    uint32_t bytesRead = 0;
    ASSERT_EQ(OH_UsbSerial_Read(dev, buffer, TEST_BUFFER_SIZE, &bytesRead), USB_SERIAL_DDK_NO_PERM);
    DeleteUsbSerialDeviceHandle(&dev);
}

/*
 * @tc.name: WriteNoPermTest
 * @tc.desc: Calls the real usb_serial_ddk_service. The service rejects the request with
 *           USB_SERIAL_DDK_NO_PERM because the test process has no
 *           ohos.permission.ACCESS_DDK_USB_SERIAL.
 */
HWTEST_F(SerialDdkPermissionTest, WriteNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_UsbSerial_Init(), USB_SERIAL_DDK_NO_PERM);

    UsbSerial_Device *dev = NewSerialDeviceHandle();
    ASSERT_NE(dev, nullptr);
    uint8_t buffer[TEST_BUFFER_SIZE] = {};
    uint32_t bytesWritten = TEST_BUFFER_SIZE;
    ASSERT_EQ(OH_UsbSerial_Write(dev, buffer, TEST_BUFFER_SIZE, &bytesWritten), USB_SERIAL_DDK_NO_PERM);
    ASSERT_EQ(bytesWritten, 0u);
    DeleteUsbSerialDeviceHandle(&dev);
}

/*
 * @tc.name: SetBaudRateNoPermTest
 * @tc.desc: Calls the real usb_serial_ddk_service. The service rejects the request with
 *           USB_SERIAL_DDK_NO_PERM because the test process has no
 *           ohos.permission.ACCESS_DDK_USB_SERIAL.
 */
HWTEST_F(SerialDdkPermissionTest, SetBaudRateNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_UsbSerial_Init(), USB_SERIAL_DDK_NO_PERM);

    UsbSerial_Device *dev = NewSerialDeviceHandle();
    ASSERT_NE(dev, nullptr);
    ASSERT_EQ(OH_UsbSerial_SetBaudRate(dev, 9600), USB_SERIAL_DDK_NO_PERM);
    DeleteUsbSerialDeviceHandle(&dev);
}

/*
 * @tc.name: SetParamsNoPermTest
 * @tc.desc: Calls the real usb_serial_ddk_service. The service rejects the request with
 *           USB_SERIAL_DDK_NO_PERM because the test process has no
 *           ohos.permission.ACCESS_DDK_USB_SERIAL.
 */
HWTEST_F(SerialDdkPermissionTest, SetParamsNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_UsbSerial_Init(), USB_SERIAL_DDK_NO_PERM);

    UsbSerial_Device *dev = NewSerialDeviceHandle();
    ASSERT_NE(dev, nullptr);
    UsbSerial_Params params = {};
    params.baudRate = 9600;
    ASSERT_EQ(OH_UsbSerial_SetParams(dev, &params), USB_SERIAL_DDK_NO_PERM);
    DeleteUsbSerialDeviceHandle(&dev);
}

/*
 * @tc.name: SetTimeoutNoPermTest
 * @tc.desc: Calls the real usb_serial_ddk_service. The service rejects the request with
 *           USB_SERIAL_DDK_NO_PERM because the test process has no
 *           ohos.permission.ACCESS_DDK_USB_SERIAL.
 */
HWTEST_F(SerialDdkPermissionTest, SetTimeoutNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_UsbSerial_Init(), USB_SERIAL_DDK_NO_PERM);

    UsbSerial_Device *dev = NewSerialDeviceHandle();
    ASSERT_NE(dev, nullptr);
    ASSERT_EQ(OH_UsbSerial_SetTimeout(dev, 1000), USB_SERIAL_DDK_NO_PERM);
    DeleteUsbSerialDeviceHandle(&dev);
}

/*
 * @tc.name: SetFlowControlNoPermTest
 * @tc.desc: Calls the real usb_serial_ddk_service. The service rejects the request with
 *           USB_SERIAL_DDK_NO_PERM because the test process has no
 *           ohos.permission.ACCESS_DDK_USB_SERIAL.
 */
HWTEST_F(SerialDdkPermissionTest, SetFlowControlNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_UsbSerial_Init(), USB_SERIAL_DDK_NO_PERM);

    UsbSerial_Device *dev = NewSerialDeviceHandle();
    ASSERT_NE(dev, nullptr);
    ASSERT_EQ(OH_UsbSerial_SetFlowControl(dev, USB_SERIAL_NO_FLOW_CONTROL), USB_SERIAL_DDK_NO_PERM);
    DeleteUsbSerialDeviceHandle(&dev);
}

/*
 * @tc.name: FlushNoPermTest
 * @tc.desc: Calls the real usb_serial_ddk_service. The service rejects the request with
 *           USB_SERIAL_DDK_NO_PERM because the test process has no
 *           ohos.permission.ACCESS_DDK_USB_SERIAL.
 */
HWTEST_F(SerialDdkPermissionTest, FlushNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_UsbSerial_Init(), USB_SERIAL_DDK_NO_PERM);

    UsbSerial_Device *dev = NewSerialDeviceHandle();
    ASSERT_NE(dev, nullptr);
    ASSERT_EQ(OH_UsbSerial_Flush(dev), USB_SERIAL_DDK_NO_PERM);
    DeleteUsbSerialDeviceHandle(&dev);
}

/*
 * @tc.name: FlushInputNoPermTest
 * @tc.desc: Calls the real usb_serial_ddk_service. The service rejects the request with
 *           USB_SERIAL_DDK_NO_PERM because the test process has no
 *           ohos.permission.ACCESS_DDK_USB_SERIAL.
 */
HWTEST_F(SerialDdkPermissionTest, FlushInputNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_UsbSerial_Init(), USB_SERIAL_DDK_NO_PERM);

    UsbSerial_Device *dev = NewSerialDeviceHandle();
    ASSERT_NE(dev, nullptr);
    ASSERT_EQ(OH_UsbSerial_FlushInput(dev), USB_SERIAL_DDK_NO_PERM);
    DeleteUsbSerialDeviceHandle(&dev);
}

/*
 * @tc.name: FlushOutputNoPermTest
 * @tc.desc: Calls the real usb_serial_ddk_service. The service rejects the request with
 *           USB_SERIAL_DDK_NO_PERM because the test process has no
 *           ohos.permission.ACCESS_DDK_USB_SERIAL.
 */
HWTEST_F(SerialDdkPermissionTest, FlushOutputNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_UsbSerial_Init(), USB_SERIAL_DDK_NO_PERM);

    UsbSerial_Device *dev = NewSerialDeviceHandle();
    ASSERT_NE(dev, nullptr);
    ASSERT_EQ(OH_UsbSerial_FlushOutput(dev), USB_SERIAL_DDK_NO_PERM);
    DeleteUsbSerialDeviceHandle(&dev);
}
} // namespace
