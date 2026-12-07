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

#include "scsi_peripheral_api.h"
#include "scsi_peripheral_types.h"
#include "v1_0/iscsi_peripheral_ddk.h"

using namespace testing::ext;

void SetDdk(OHOS::sptr<OHOS::HDI::Usb::ScsiDdk::V1_0::IScsiPeripheralDdk> &ddk);
ScsiPeripheral_Device *NewScsiPeripheralDevice();
void DeleteScsiPeripheralDevice(ScsiPeripheral_Device **dev);

namespace {

constexpr uint64_t TEST_DEVICE_ID = 1;
constexpr uint8_t TEST_INTERFACE_INDEX = 0;
constexpr uint32_t TEST_BUFFER_SIZE = 64;
constexpr uint8_t TEST_CDB_LENGTH = 6;

class ScsiDdkPermissionTest : public testing::Test {
protected:
    void TearDown() override
    {
        OHOS::sptr<OHOS::HDI::Usb::ScsiDdk::V1_0::IScsiPeripheralDdk> nullDdk = nullptr;
        SetDdk(nullDdk);
    }
};

/*
 * @tc.name: InitNoPermTest
 * @tc.desc: Calls the real scsi_peripheral_ddk_service. The service rejects the request with
 *           SCSIPERIPHERAL_DDK_NO_PERM because the test process has no
 *           ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL.
 */
HWTEST_F(ScsiDdkPermissionTest, InitNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_ScsiPeripheral_Init(), SCSIPERIPHERAL_DDK_NO_PERM);
}

/*
 * @tc.name: ReleaseNoPermTest
 * @tc.desc: Calls the real scsi_peripheral_ddk_service. The service rejects the request with
 *           SCSIPERIPHERAL_DDK_NO_PERM because the test process has no
 *           ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL.
 */
HWTEST_F(ScsiDdkPermissionTest, ReleaseNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_ScsiPeripheral_Init(), SCSIPERIPHERAL_DDK_NO_PERM);
    ASSERT_EQ(OH_ScsiPeripheral_Release(), SCSIPERIPHERAL_DDK_NO_PERM);
}

/*
 * @tc.name: OpenNoPermTest
 * @tc.desc: Calls the real scsi_peripheral_ddk_service. The service rejects the request with
 *           SCSIPERIPHERAL_DDK_NO_PERM because the test process has no
 *           ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL.
 */
HWTEST_F(ScsiDdkPermissionTest, OpenNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_ScsiPeripheral_Init(), SCSIPERIPHERAL_DDK_NO_PERM);

    ScsiPeripheral_Device *dev = nullptr;
    ASSERT_EQ(OH_ScsiPeripheral_Open(TEST_DEVICE_ID, TEST_INTERFACE_INDEX, &dev), SCSIPERIPHERAL_DDK_NO_PERM);
    DeleteScsiPeripheralDevice(&dev);
}

/*
 * @tc.name: CloseNoPermTest
 * @tc.desc: Calls the real scsi_peripheral_ddk_service. The service rejects the request with
 *           SCSIPERIPHERAL_DDK_NO_PERM because the test process has no
 *           ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL.
 */
HWTEST_F(ScsiDdkPermissionTest, CloseNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_ScsiPeripheral_Init(), SCSIPERIPHERAL_DDK_NO_PERM);

    ScsiPeripheral_Device *dev = NewScsiPeripheralDevice();
    ASSERT_NE(dev, nullptr);
    ASSERT_EQ(OH_ScsiPeripheral_Close(&dev), SCSIPERIPHERAL_DDK_NO_PERM);
    ASSERT_EQ(dev, nullptr);
}

/*
 * @tc.name: TestUnitReadyNoPermTest
 * @tc.desc: Calls the real scsi_peripheral_ddk_service. The service rejects the request with
 *           SCSIPERIPHERAL_DDK_NO_PERM because the test process has no
 *           ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL.
 */
HWTEST_F(ScsiDdkPermissionTest, TestUnitReadyNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_ScsiPeripheral_Init(), SCSIPERIPHERAL_DDK_NO_PERM);

    ScsiPeripheral_Device *dev = NewScsiPeripheralDevice();
    ASSERT_NE(dev, nullptr);
    ScsiPeripheral_TestUnitReadyRequest request = {};
    ScsiPeripheral_Response response = {};
    ASSERT_EQ(OH_ScsiPeripheral_TestUnitReady(dev, &request, &response), SCSIPERIPHERAL_DDK_NO_PERM);
    DeleteScsiPeripheralDevice(&dev);
}

/*
 * @tc.name: InquiryNoPermTest
 * @tc.desc: Calls the real scsi_peripheral_ddk_service. The service rejects the request with
 *           SCSIPERIPHERAL_DDK_NO_PERM because the test process has no
 *           ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL.
 */
HWTEST_F(ScsiDdkPermissionTest, InquiryNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_ScsiPeripheral_Init(), SCSIPERIPHERAL_DDK_NO_PERM);

    ScsiPeripheral_Device *dev = NewScsiPeripheralDevice();
    ASSERT_NE(dev, nullptr);
    uint8_t data[TEST_BUFFER_SIZE] = {};
    ScsiPeripheral_DeviceMemMap memMap = {data, TEST_BUFFER_SIZE, 0, TEST_BUFFER_SIZE, 0};
    ScsiPeripheral_InquiryRequest request = {};
    ScsiPeripheral_InquiryInfo inquiryInfo = {};
    inquiryInfo.data = &memMap;
    ScsiPeripheral_Response response = {};
    ASSERT_EQ(OH_ScsiPeripheral_Inquiry(dev, &request, &inquiryInfo, &response), SCSIPERIPHERAL_DDK_NO_PERM);
    DeleteScsiPeripheralDevice(&dev);
}

/*
 * @tc.name: ReadCapacity10NoPermTest
 * @tc.desc: Calls the real scsi_peripheral_ddk_service. The service rejects the request with
 *           SCSIPERIPHERAL_DDK_NO_PERM because the test process has no
 *           ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL.
 */
HWTEST_F(ScsiDdkPermissionTest, ReadCapacity10NoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_ScsiPeripheral_Init(), SCSIPERIPHERAL_DDK_NO_PERM);

    ScsiPeripheral_Device *dev = NewScsiPeripheralDevice();
    ASSERT_NE(dev, nullptr);
    ScsiPeripheral_ReadCapacityRequest request = {};
    ScsiPeripheral_CapacityInfo capacityInfo = {};
    ScsiPeripheral_Response response = {};
    ASSERT_EQ(OH_ScsiPeripheral_ReadCapacity10(dev, &request, &capacityInfo, &response), SCSIPERIPHERAL_DDK_NO_PERM);
    DeleteScsiPeripheralDevice(&dev);
}

/*
 * @tc.name: RequestSenseNoPermTest
 * @tc.desc: Calls the real scsi_peripheral_ddk_service. The service rejects the request with
 *           SCSIPERIPHERAL_DDK_NO_PERM because the test process has no
 *           ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL.
 */
HWTEST_F(ScsiDdkPermissionTest, RequestSenseNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_ScsiPeripheral_Init(), SCSIPERIPHERAL_DDK_NO_PERM);

    ScsiPeripheral_Device *dev = NewScsiPeripheralDevice();
    ASSERT_NE(dev, nullptr);
    ScsiPeripheral_RequestSenseRequest request = {};
    ScsiPeripheral_Response response = {};
    ASSERT_EQ(OH_ScsiPeripheral_RequestSense(dev, &request, &response), SCSIPERIPHERAL_DDK_NO_PERM);
    DeleteScsiPeripheralDevice(&dev);
}

/*
 * @tc.name: Read10NoPermTest
 * @tc.desc: Calls the real scsi_peripheral_ddk_service. The service rejects the request with
 *           SCSIPERIPHERAL_DDK_NO_PERM because the test process has no
 *           ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL.
 */
HWTEST_F(ScsiDdkPermissionTest, Read10NoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_ScsiPeripheral_Init(), SCSIPERIPHERAL_DDK_NO_PERM);

    ScsiPeripheral_Device *dev = NewScsiPeripheralDevice();
    ASSERT_NE(dev, nullptr);
    uint8_t data[TEST_BUFFER_SIZE] = {};
    ScsiPeripheral_DeviceMemMap memMap = {data, TEST_BUFFER_SIZE, 0, TEST_BUFFER_SIZE, 0};
    ScsiPeripheral_IORequest request = {};
    request.data = &memMap;
    ScsiPeripheral_Response response = {};
    ASSERT_EQ(OH_ScsiPeripheral_Read10(dev, &request, &response), SCSIPERIPHERAL_DDK_NO_PERM);
    DeleteScsiPeripheralDevice(&dev);
}

/*
 * @tc.name: Write10NoPermTest
 * @tc.desc: Calls the real scsi_peripheral_ddk_service. The service rejects the request with
 *           SCSIPERIPHERAL_DDK_NO_PERM because the test process has no
 *           ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL.
 */
HWTEST_F(ScsiDdkPermissionTest, Write10NoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_ScsiPeripheral_Init(), SCSIPERIPHERAL_DDK_NO_PERM);

    ScsiPeripheral_Device *dev = NewScsiPeripheralDevice();
    ASSERT_NE(dev, nullptr);
    uint8_t data[TEST_BUFFER_SIZE] = {};
    ScsiPeripheral_DeviceMemMap memMap = {data, TEST_BUFFER_SIZE, 0, TEST_BUFFER_SIZE, 0};
    ScsiPeripheral_IORequest request = {};
    request.data = &memMap;
    ScsiPeripheral_Response response = {};
    ASSERT_EQ(OH_ScsiPeripheral_Write10(dev, &request, &response), SCSIPERIPHERAL_DDK_NO_PERM);
    DeleteScsiPeripheralDevice(&dev);
}

/*
 * @tc.name: Verify10NoPermTest
 * @tc.desc: Calls the real scsi_peripheral_ddk_service. The service rejects the request with
 *           SCSIPERIPHERAL_DDK_NO_PERM because the test process has no
 *           ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL.
 */
HWTEST_F(ScsiDdkPermissionTest, Verify10NoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_ScsiPeripheral_Init(), SCSIPERIPHERAL_DDK_NO_PERM);

    ScsiPeripheral_Device *dev = NewScsiPeripheralDevice();
    ASSERT_NE(dev, nullptr);
    ScsiPeripheral_VerifyRequest request = {};
    ScsiPeripheral_Response response = {};
    ASSERT_EQ(OH_ScsiPeripheral_Verify10(dev, &request, &response), SCSIPERIPHERAL_DDK_NO_PERM);
    DeleteScsiPeripheralDevice(&dev);
}

/*
 * @tc.name: SendRequestByCdbNoPermTest
 * @tc.desc: Calls the real scsi_peripheral_ddk_service. The service rejects the request with
 *           SCSIPERIPHERAL_DDK_NO_PERM because the test process has no
 *           ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL.
 */
HWTEST_F(ScsiDdkPermissionTest, SendRequestByCdbNoPermTest, TestSize.Level1)
{
    ASSERT_EQ(OH_ScsiPeripheral_Init(), SCSIPERIPHERAL_DDK_NO_PERM);

    ScsiPeripheral_Device *dev = NewScsiPeripheralDevice();
    ASSERT_NE(dev, nullptr);
    uint8_t data[TEST_BUFFER_SIZE] = {};
    ScsiPeripheral_DeviceMemMap memMap = {data, TEST_BUFFER_SIZE, 0, TEST_BUFFER_SIZE, 0};
    ScsiPeripheral_Request request = {};
    request.cdbLength = TEST_CDB_LENGTH;
    request.data = &memMap;
    ScsiPeripheral_Response response = {};
    ASSERT_EQ(OH_ScsiPeripheral_SendRequestByCdb(dev, &request, &response), SCSIPERIPHERAL_DDK_NO_PERM);
    DeleteScsiPeripheralDevice(&dev);
}
} // namespace
