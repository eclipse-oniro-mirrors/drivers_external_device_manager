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
 * Happy-path mock tests for the SCSI peripheral DDK: the injected gmock
 * IScsiPeripheralDdk returns SUCCESS with controlled data (mock HDI values),
 * so the data-plane of scsi_ddk_api.cpp (device handle assembly, memmap
 * normalize/restore, transferred-length propagation) is verified without any
 * real SCSI peripheral.
 */

#include <fcntl.h>
#include <unistd.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "scsi_peripheral_api.h"
#include "v1_0/iscsi_peripheral_ddk.h"

using namespace std;
using namespace testing::ext;
using namespace OHOS::HDI::Usb::ScsiDdk::V1_0;

void SetDdk(OHOS::sptr<IScsiPeripheralDdk>&);

namespace {
constexpr int TEST_TIMES = 1;
constexpr uint64_t TEST_DEVICE_ID = (6ULL << 32) | 2;
constexpr uint8_t TEST_INTERFACE_INDEX = 0;
constexpr size_t BUFFER_SIZE = 1024;
// argument index of memMapFd in the HDI Open(deviceId, interfaceIndex, dev, memMapFd)
constexpr int MEM_MAP_FD_ARG_INDEX = 3;
constexpr uint32_t TEST_TRANSFERRED_LENGTH = 8;

class MockScsiPeripheralDdk : public IScsiPeripheralDdk {
public:
    MOCK_METHOD(int, Init, (), (override));
    MOCK_METHOD(int, Release, (), (override));
    MOCK_METHOD(int, Open, (uint64_t deviceId, uint8_t interfaceIndex, ScsiPeripheralDevice &dev, int &memMapFd),
        (override));
    MOCK_METHOD(int, Close, (const ScsiPeripheralDevice &dev), (override));
    MOCK_METHOD(int, ReadCapacity10, (const ScsiPeripheralDevice &dev, const ScsiPeripheralReadCapacityRequest &request,
        ScsiPeripheralCapacityInfo &capacityInfo, ScsiPeripheralResponse &response), (override));
    MOCK_METHOD(int, TestUnitReady, (const ScsiPeripheralDevice &dev, const ScsiPeripheralTestUnitReadyRequest &request,
        ScsiPeripheralResponse &response), (override));
    MOCK_METHOD(int, Inquiry, (const ScsiPeripheralDevice &dev, const ScsiPeripheralInquiryRequest &request,
        ScsiPeripheralInquiryInfo &inquiryInfo, ScsiPeripheralResponse &response), (override));
    MOCK_METHOD(int, RequestSense, (const ScsiPeripheralDevice &dev, const ScsiPeripheralRequestSenseRequest &request,
        ScsiPeripheralResponse &response), (override));
    MOCK_METHOD(int, Read10, (const ScsiPeripheralDevice &dev, const ScsiPeripheralIORequest &request,
        ScsiPeripheralResponse &response), (override));
    MOCK_METHOD(int, Write10, (const ScsiPeripheralDevice &dev, const ScsiPeripheralIORequest &request,
        ScsiPeripheralResponse &response), (override));
    MOCK_METHOD(int, Verify10, (const ScsiPeripheralDevice &dev, const ScsiPeripheralVerifyRequest &request,
        ScsiPeripheralResponse &response), (override));
    MOCK_METHOD(int, SendRequestByCDB, (const ScsiPeripheralDevice &dev, const ScsiPeripheralRequest &request,
        ScsiPeripheralResponse &response), (override));
};

class ScsiSuccessTest : public testing::Test {
protected:
    void TearDown() override
    {
        OHOS::sptr<IScsiPeripheralDdk> nullDdk = nullptr;
        SetDdk(nullDdk);
    }

    // open a device whose mock HDI Open returns success; the mock fills
    // memMapFd with a valid fd because the framework Close calls close(fd)
    // and an invalid fd (-1) would turn the close result into IO_ERROR
    ScsiPeripheral_Device *OpenSuccessDevice(const OHOS::sptr<MockScsiPeripheralDdk> &mockDdk)
    {
        EXPECT_CALL(*mockDdk, Open(TEST_DEVICE_ID, TEST_INTERFACE_INDEX, testing::_, testing::_))
            .Times(TEST_TIMES)
            .WillOnce(testing::DoAll(testing::SetArgReferee<MEM_MAP_FD_ARG_INDEX>(::open("/dev/null", O_RDONLY)),
                testing::Return(0)));
        ScsiPeripheral_Device *dev = nullptr;
        if (OH_ScsiPeripheral_Open(TEST_DEVICE_ID, TEST_INTERFACE_INDEX, &dev) != SCSIPERIPHERAL_DDK_SUCCESS) {
            return nullptr;
        }
        return dev;
    }

    void CloseDevice(const OHOS::sptr<MockScsiPeripheralDdk> &mockDdk, ScsiPeripheral_Device **dev)
    {
        EXPECT_CALL(*mockDdk, Close(testing::_)).Times(TEST_TIMES).WillOnce(testing::Return(0));
        ASSERT_EQ(OH_ScsiPeripheral_Close(dev), SCSIPERIPHERAL_DDK_SUCCESS);
        EXPECT_EQ(*dev, nullptr);
    }
};
} // namespace

/*
 * NOTE: OH_ScsiPeripheral_Init is intentionally NOT tested here: it bypasses
 * the SetDdk seam (it always resolves the real HDI service), so calling it in
 * a mock test would touch the real service and pollute the global lifecycle
 * state. The Init/Release state machine is covered by the mock-based
 * lifecycle cases in ddk_scsi_test.cpp.
 */

HWTEST_F(ScsiSuccessTest, OpenCloseCycle001, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);

    ScsiPeripheral_Device *dev = OpenSuccessDevice(mockDdk);
    ASSERT_NE(dev, nullptr);
    CloseDevice(mockDdk, &dev);
}

HWTEST_F(ScsiSuccessTest, TestUnitReadySuccess001, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    ScsiPeripheral_Device *dev = OpenSuccessDevice(mockDdk);
    ASSERT_NE(dev, nullptr);

    ScsiPeripheral_TestUnitReadyRequest request = {0};
    ScsiPeripheral_Response response = {{0}};
    EXPECT_CALL(*mockDdk, TestUnitReady(testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(0));
    ASSERT_EQ(OH_ScsiPeripheral_TestUnitReady(dev, &request, &response), SCSIPERIPHERAL_DDK_SUCCESS);

    CloseDevice(mockDdk, &dev);
}

HWTEST_F(ScsiSuccessTest, RequestSenseSuccess001, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    ScsiPeripheral_Device *dev = OpenSuccessDevice(mockDdk);
    ASSERT_NE(dev, nullptr);

    ScsiPeripheral_RequestSenseRequest request = {0};
    ScsiPeripheral_Response response = {{0}};
    EXPECT_CALL(*mockDdk, RequestSense(testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(0));
    ASSERT_EQ(OH_ScsiPeripheral_RequestSense(dev, &request, &response), SCSIPERIPHERAL_DDK_SUCCESS);

    CloseDevice(mockDdk, &dev);
}

HWTEST_F(ScsiSuccessTest, ReadCapacity10Success001, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    ScsiPeripheral_Device *dev = OpenSuccessDevice(mockDdk);
    ASSERT_NE(dev, nullptr);

    ScsiPeripheral_ReadCapacityRequest request = {0};
    ScsiPeripheral_CapacityInfo capacityInfo = {0};
    ScsiPeripheral_Response response = {{0}};
    EXPECT_CALL(*mockDdk, ReadCapacity10(testing::_, testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(0));
    ASSERT_EQ(OH_ScsiPeripheral_ReadCapacity10(dev, &request, &capacityInfo, &response),
        SCSIPERIPHERAL_DDK_SUCCESS);

    CloseDevice(mockDdk, &dev);
}

HWTEST_F(ScsiSuccessTest, InquirySuccess001, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    ScsiPeripheral_Device *dev = OpenSuccessDevice(mockDdk);
    ASSERT_NE(dev, nullptr);

    uint8_t buffer[BUFFER_SIZE] = {0};
    ScsiPeripheral_InquiryRequest request = {0};
    ScsiPeripheral_InquiryInfo inquiryInfo = {0};
    ScsiPeripheral_DeviceMemMap memMap = {buffer, BUFFER_SIZE, 0, BUFFER_SIZE, 0};
    inquiryInfo.data = &memMap;
    ScsiPeripheral_Response response = {{0}};

    EXPECT_CALL(*mockDdk, Inquiry(testing::_, testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(0));
    ASSERT_EQ(OH_ScsiPeripheral_Inquiry(dev, &request, &inquiryInfo, &response), SCSIPERIPHERAL_DDK_SUCCESS);

    CloseDevice(mockDdk, &dev);
}

HWTEST_F(ScsiSuccessTest, Read10Success001, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    ScsiPeripheral_Device *dev = OpenSuccessDevice(mockDdk);
    ASSERT_NE(dev, nullptr);

    uint8_t buffer[BUFFER_SIZE] = {0};
    ScsiPeripheral_IORequest request = {0};
    ScsiPeripheral_DeviceMemMap memMap = {buffer, BUFFER_SIZE, 0, BUFFER_SIZE, 0};
    request.data = &memMap;
    ScsiPeripheral_Response response = {{0}};

    EXPECT_CALL(*mockDdk, Read10(testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Invoke([](const ScsiPeripheralDevice &, const ScsiPeripheralIORequest &,
            ScsiPeripheralResponse &resp) -> int {
            resp.transferredLength = TEST_TRANSFERRED_LENGTH;
            return 0;
        }));
    ASSERT_EQ(OH_ScsiPeripheral_Read10(dev, &request, &response), SCSIPERIPHERAL_DDK_SUCCESS);
    EXPECT_EQ(response.transferredLength, TEST_TRANSFERRED_LENGTH);

    CloseDevice(mockDdk, &dev);
}

HWTEST_F(ScsiSuccessTest, Write10Success001, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    ScsiPeripheral_Device *dev = OpenSuccessDevice(mockDdk);
    ASSERT_NE(dev, nullptr);

    uint8_t buffer[BUFFER_SIZE] = {0};
    ScsiPeripheral_IORequest request = {0};
    ScsiPeripheral_DeviceMemMap memMap = {buffer, BUFFER_SIZE, 0, BUFFER_SIZE, 0};
    request.data = &memMap;
    ScsiPeripheral_Response response = {{0}};

    EXPECT_CALL(*mockDdk, Write10(testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Invoke([](const ScsiPeripheralDevice &, const ScsiPeripheralIORequest &,
            ScsiPeripheralResponse &resp) -> int {
            resp.transferredLength = TEST_TRANSFERRED_LENGTH;
            return 0;
        }));
    ASSERT_EQ(OH_ScsiPeripheral_Write10(dev, &request, &response), SCSIPERIPHERAL_DDK_SUCCESS);
    EXPECT_EQ(response.transferredLength, TEST_TRANSFERRED_LENGTH);

    CloseDevice(mockDdk, &dev);
}

HWTEST_F(ScsiSuccessTest, Read10RestoreMemMap001, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    ScsiPeripheral_Device *dev = OpenSuccessDevice(mockDdk);
    ASSERT_NE(dev, nullptr);

    // offset != 0: NormalizeMemMap moves the offset window to the buffer head
    // before the HDI call and RestoreMemMap moves it back afterwards. The HDI
    // mock cannot touch the user buffer (the real service writes through the
    // shared memory mapping), so the observable contract is that the offset
    // window survives the normalize/restore round-trip unchanged
    uint8_t buffer[BUFFER_SIZE] = {0};
    ScsiPeripheral_IORequest request = {0};
    ScsiPeripheral_DeviceMemMap memMap = {buffer, BUFFER_SIZE, 8, 8, 0};
    request.data = &memMap;
    for (int i = 0; i < 8; i++) {
        buffer[memMap.offset + i] = 0xB0 + i;
    }
    ScsiPeripheral_Response response = {{0}};

    EXPECT_CALL(*mockDdk, Read10(testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Invoke([](const ScsiPeripheralDevice &, const ScsiPeripheralIORequest &,
            ScsiPeripheralResponse &resp) -> int {
            resp.transferredLength = TEST_TRANSFERRED_LENGTH;
            return 0;
        }));
    ASSERT_EQ(OH_ScsiPeripheral_Read10(dev, &request, &response), SCSIPERIPHERAL_DDK_SUCCESS);
    // the offset window is preserved by the normalize/restore round-trip
    for (int i = 0; i < 8; i++) {
        EXPECT_EQ(buffer[memMap.offset + i], 0xB0 + i);
    }

    CloseDevice(mockDdk, &dev);
}

HWTEST_F(ScsiSuccessTest, SendRequestByCDBSuccess001, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    ScsiPeripheral_Device *dev = OpenSuccessDevice(mockDdk);
    ASSERT_NE(dev, nullptr);

    uint8_t buffer[BUFFER_SIZE] = {0};
    ScsiPeripheral_Request request = {{0}};
    // a non-zero command block length is required by the framework validation
    request.cdbLength = 16;
    ScsiPeripheral_DeviceMemMap memMap = {buffer, BUFFER_SIZE, 0, BUFFER_SIZE, 0};
    request.data = &memMap;
    ScsiPeripheral_Response response = {{0}};

    EXPECT_CALL(*mockDdk, SendRequestByCDB(testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(0));
    ASSERT_EQ(OH_ScsiPeripheral_SendRequestByCdb(dev, &request, &response), SCSIPERIPHERAL_DDK_SUCCESS);

    CloseDevice(mockDdk, &dev);
}

