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

#include "hid_ddk_api.h"
#include "hid_ddk_types.h"

using namespace testing::ext;

extern "C" {
Hid_DeviceHandle *NewHidDeviceHandle(void);
void DeleteHidDeviceHandle(Hid_DeviceHandle **dev);
}

namespace {

constexpr uint64_t TEST_DEVICE_ID = 1;
constexpr uint8_t TEST_INTERFACE_INDEX = 0;
constexpr uint32_t TEST_BUFFER_SIZE = 64;

class HidDdkPermissionTest : public testing::Test {};

/*
 * @tc.name: InitNoPermTest
 * @tc.desc: Calls the real hid_ddk_service. The service rejects the request with
 *           HID_DDK_NO_PERM because the test process has no ohos.permission.ACCESS_DDK_HID.
 */
HWTEST_F(HidDdkPermissionTest, InitNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_Hid_Init(), HID_DDK_NO_PERM);
}

/*
 * @tc.name: ReleaseNoPermTest
 * @tc.desc: Calls the real hid_ddk_service. The service rejects the request with
 *           HID_DDK_NO_PERM because the test process has no ohos.permission.ACCESS_DDK_HID.
 */
HWTEST_F(HidDdkPermissionTest, ReleaseNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_Hid_Init(), HID_DDK_NO_PERM);
    ASSERT_EQ(OH_Hid_Release(), HID_DDK_NO_PERM);
}

/*
 * @tc.name: CreateDeviceNoPermTest
 * @tc.desc: Calls the real hid_ddk_service. The service rejects the request with
 *           HID_DDK_NO_PERM because the test process has no ohos.permission.ACCESS_DDK_HID.
 */
HWTEST_F(HidDdkPermissionTest, CreateDeviceNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_Hid_Init(), HID_DDK_NO_PERM);

    const char *deviceName = "hid_permission_test";
    Hid_Device device = {};
    device.deviceName = deviceName;
    Hid_EventProperties properties = {};
    ASSERT_EQ(OH_Hid_CreateDevice(&device, &properties), HID_DDK_NO_PERM);
}

/*
 * @tc.name: EmitEventNoPermTest
 * @tc.desc: Calls the real hid_ddk_service. The service rejects the request with
 *           HID_DDK_NO_PERM because the test process has no ohos.permission.ACCESS_DDK_HID.
 */
HWTEST_F(HidDdkPermissionTest, EmitEventNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_Hid_Init(), HID_DDK_NO_PERM);

    Hid_EmitItem items[1] = {};
    ASSERT_EQ(OH_Hid_EmitEvent(0, items, 1), HID_DDK_NO_PERM);
}

/*
 * @tc.name: DestroyDeviceNoPermTest
 * @tc.desc: Calls the real hid_ddk_service. The service rejects the request with
 *           HID_DDK_NO_PERM because the test process has no ohos.permission.ACCESS_DDK_HID.
 */
HWTEST_F(HidDdkPermissionTest, DestroyDeviceNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_Hid_Init(), HID_DDK_NO_PERM);
    ASSERT_EQ(OH_Hid_DestroyDevice(0), HID_DDK_NO_PERM);
}

/*
 * @tc.name: OpenNoPermTest
 * @tc.desc: Calls the real hid_ddk_service. The service rejects the request with
 *           HID_DDK_NO_PERM because the test process has no ohos.permission.ACCESS_DDK_HID.
 */
HWTEST_F(HidDdkPermissionTest, OpenNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_Hid_Init(), HID_DDK_NO_PERM);

    Hid_DeviceHandle *dev = nullptr;
    ASSERT_EQ(OH_Hid_Open(TEST_DEVICE_ID, TEST_INTERFACE_INDEX, &dev), HID_DDK_NO_PERM);
    DeleteHidDeviceHandle(&dev);
    ASSERT_EQ(dev, nullptr);
}

/*
 * @tc.name: CloseNoPermTest
 * @tc.desc: Calls the real hid_ddk_service. The service rejects the request with
 *           HID_DDK_NO_PERM because the test process has no ohos.permission.ACCESS_DDK_HID.
 */
HWTEST_F(HidDdkPermissionTest, CloseNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_Hid_Init(), HID_DDK_NO_PERM);

    Hid_DeviceHandle *dev = NewHidDeviceHandle();
    ASSERT_NE(dev, nullptr);
    ASSERT_EQ(OH_Hid_Close(&dev), HID_DDK_NO_PERM);
    ASSERT_EQ(dev, nullptr);
}

/*
 * @tc.name: WriteNoPermTest
 * @tc.desc: Calls the real hid_ddk_service. The service rejects the request with
 *           HID_DDK_NO_PERM because the test process has no ohos.permission.ACCESS_DDK_HID.
 */
HWTEST_F(HidDdkPermissionTest, WriteNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_Hid_Init(), HID_DDK_NO_PERM);

    Hid_DeviceHandle *dev = NewHidDeviceHandle();
    ASSERT_NE(dev, nullptr);
    uint8_t data[TEST_BUFFER_SIZE] = {};
    uint32_t bytesWritten = TEST_BUFFER_SIZE;
    ASSERT_EQ(OH_Hid_Write(dev, data, TEST_BUFFER_SIZE, &bytesWritten), HID_DDK_NO_PERM);
    ASSERT_EQ(bytesWritten, 0u);
    DeleteHidDeviceHandle(&dev);
}

/*
 * @tc.name: ReadTimeoutNoPermTest
 * @tc.desc: Calls the real hid_ddk_service. The service rejects the request with
 *           HID_DDK_NO_PERM because the test process has no ohos.permission.ACCESS_DDK_HID.
 */
HWTEST_F(HidDdkPermissionTest, ReadTimeoutNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_Hid_Init(), HID_DDK_NO_PERM);

    Hid_DeviceHandle *dev = NewHidDeviceHandle();
    ASSERT_NE(dev, nullptr);
    uint8_t data[TEST_BUFFER_SIZE] = {};
    uint32_t bytesRead = 0;
    ASSERT_EQ(OH_Hid_ReadTimeout(dev, data, TEST_BUFFER_SIZE, 100, &bytesRead), HID_DDK_NO_PERM);
    DeleteHidDeviceHandle(&dev);
}

/*
 * @tc.name: ReadNoPermTest
 * @tc.desc: Calls the real hid_ddk_service. The service rejects the request with
 *           HID_DDK_NO_PERM because the test process has no ohos.permission.ACCESS_DDK_HID.
 */
HWTEST_F(HidDdkPermissionTest, ReadNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_Hid_Init(), HID_DDK_NO_PERM);

    Hid_DeviceHandle *dev = NewHidDeviceHandle();
    ASSERT_NE(dev, nullptr);
    uint8_t data[TEST_BUFFER_SIZE] = {};
    uint32_t bytesRead = 0;
    ASSERT_EQ(OH_Hid_Read(dev, data, TEST_BUFFER_SIZE, &bytesRead), HID_DDK_NO_PERM);
    DeleteHidDeviceHandle(&dev);
}

/*
 * @tc.name: SetNonBlockingNoPermTest
 * @tc.desc: Calls the real hid_ddk_service. The service rejects the request with
 *           HID_DDK_NO_PERM because the test process has no ohos.permission.ACCESS_DDK_HID.
 */
HWTEST_F(HidDdkPermissionTest, SetNonBlockingNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_Hid_Init(), HID_DDK_NO_PERM);

    Hid_DeviceHandle *dev = NewHidDeviceHandle();
    ASSERT_NE(dev, nullptr);
    ASSERT_EQ(OH_Hid_SetNonBlocking(dev, 1), HID_DDK_NO_PERM);
    DeleteHidDeviceHandle(&dev);
}

/*
 * @tc.name: GetRawInfoNoPermTest
 * @tc.desc: Calls the real hid_ddk_service. The service rejects the request with
 *           HID_DDK_NO_PERM because the test process has no ohos.permission.ACCESS_DDK_HID.
 */
HWTEST_F(HidDdkPermissionTest, GetRawInfoNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_Hid_Init(), HID_DDK_NO_PERM);

    Hid_DeviceHandle *dev = NewHidDeviceHandle();
    ASSERT_NE(dev, nullptr);
    Hid_RawDevInfo rawDevInfo = {};
    ASSERT_EQ(OH_Hid_GetRawInfo(dev, &rawDevInfo), HID_DDK_NO_PERM);
    DeleteHidDeviceHandle(&dev);
}

/*
 * @tc.name: GetRawNameNoPermTest
 * @tc.desc: Calls the real hid_ddk_service. The service rejects the request with
 *           HID_DDK_NO_PERM because the test process has no ohos.permission.ACCESS_DDK_HID.
 */
HWTEST_F(HidDdkPermissionTest, GetRawNameNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_Hid_Init(), HID_DDK_NO_PERM);

    Hid_DeviceHandle *dev = NewHidDeviceHandle();
    ASSERT_NE(dev, nullptr);
    char name[TEST_BUFFER_SIZE] = {};
    ASSERT_EQ(OH_Hid_GetRawName(dev, name, TEST_BUFFER_SIZE), HID_DDK_NO_PERM);
    DeleteHidDeviceHandle(&dev);
}

/*
 * @tc.name: GetPhysicalAddressNoPermTest
 * @tc.desc: Calls the real hid_ddk_service. The service rejects the request with
 *           HID_DDK_NO_PERM because the test process has no ohos.permission.ACCESS_DDK_HID.
 */
HWTEST_F(HidDdkPermissionTest, GetPhysicalAddressNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_Hid_Init(), HID_DDK_NO_PERM);

    Hid_DeviceHandle *dev = NewHidDeviceHandle();
    ASSERT_NE(dev, nullptr);
    char address[TEST_BUFFER_SIZE] = {};
    ASSERT_EQ(OH_Hid_GetPhysicalAddress(dev, address, TEST_BUFFER_SIZE), HID_DDK_NO_PERM);
    DeleteHidDeviceHandle(&dev);
}

/*
 * @tc.name: GetRawUniqueIdNoPermTest
 * @tc.desc: Calls the real hid_ddk_service. The service rejects the request with
 *           HID_DDK_NO_PERM because the test process has no ohos.permission.ACCESS_DDK_HID.
 */
HWTEST_F(HidDdkPermissionTest, GetRawUniqueIdNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_Hid_Init(), HID_DDK_NO_PERM);

    Hid_DeviceHandle *dev = NewHidDeviceHandle();
    ASSERT_NE(dev, nullptr);
    uint8_t uniqueId[TEST_BUFFER_SIZE] = {};
    ASSERT_EQ(OH_Hid_GetRawUniqueId(dev, uniqueId, TEST_BUFFER_SIZE), HID_DDK_NO_PERM);
    DeleteHidDeviceHandle(&dev);
}

/*
 * @tc.name: SendReportNoPermTest
 * @tc.desc: Calls the real hid_ddk_service. The service rejects the request with
 *           HID_DDK_NO_PERM because the test process has no ohos.permission.ACCESS_DDK_HID.
 */
HWTEST_F(HidDdkPermissionTest, SendReportNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_Hid_Init(), HID_DDK_NO_PERM);

    Hid_DeviceHandle *dev = NewHidDeviceHandle();
    ASSERT_NE(dev, nullptr);
    uint8_t report[TEST_BUFFER_SIZE] = {};
    ASSERT_EQ(OH_Hid_SendReport(dev, HID_OUTPUT_REPORT, report, TEST_BUFFER_SIZE), HID_DDK_NO_PERM);
    DeleteHidDeviceHandle(&dev);
}

/*
 * @tc.name: GetReportNoPermTest
 * @tc.desc: Calls the real hid_ddk_service. The service rejects the request with
 *           HID_DDK_NO_PERM because the test process has no ohos.permission.ACCESS_DDK_HID.
 */
HWTEST_F(HidDdkPermissionTest, GetReportNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_Hid_Init(), HID_DDK_NO_PERM);

    Hid_DeviceHandle *dev = NewHidDeviceHandle();
    ASSERT_NE(dev, nullptr);
    uint8_t report[TEST_BUFFER_SIZE] = {};
    ASSERT_EQ(OH_Hid_GetReport(dev, HID_FEATURE_REPORT, report, TEST_BUFFER_SIZE), HID_DDK_NO_PERM);
    DeleteHidDeviceHandle(&dev);
}

/*
 * @tc.name: GetReportDescriptorNoPermTest
 * @tc.desc: Calls the real hid_ddk_service. The service rejects the request with
 *           HID_DDK_NO_PERM because the test process has no ohos.permission.ACCESS_DDK_HID.
 */
HWTEST_F(HidDdkPermissionTest, GetReportDescriptorNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_Hid_Init(), HID_DDK_NO_PERM);

    Hid_DeviceHandle *dev = NewHidDeviceHandle();
    ASSERT_NE(dev, nullptr);
    uint8_t buf[TEST_BUFFER_SIZE] = {};
    uint32_t bytesRead = 0;
    ASSERT_EQ(OH_Hid_GetReportDescriptor(dev, buf, TEST_BUFFER_SIZE, &bytesRead), HID_DDK_NO_PERM);
    DeleteHidDeviceHandle(&dev);
}
} // namespace
