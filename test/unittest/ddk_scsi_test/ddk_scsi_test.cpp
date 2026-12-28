/*
 * Copyright (c) 2025 Huawei Device Co., Ltd.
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

#include "scsi_peripheral_api.h"
#include "scsi_peripheral_types.h"
#include "v2_0/iscsi_peripheral_ddk.h"
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <string>
#include <unistd.h>

using namespace std;
using namespace testing::ext;
using namespace OHOS::HDI::Usb::ScsiDdk::V2_0;

void SetDdk(OHOS::sptr<IScsiPeripheralDdk>&);
ScsiPeripheral_Device *NewScsiPeripheralDevice();
void DeleteScsiPeripheralDevice(ScsiPeripheral_Device **dev);

namespace {

constexpr int TEST_TIMES = 1;
constexpr uint8_t CDB_LENGTH  = 1;
constexpr uint32_t TEST_MAP_SIZE = 64;

class MockScsiPeripheralDdk : public IScsiPeripheralDdk {
public:
    MOCK_METHOD(int32_t, Init, (), (override));
    MOCK_METHOD(int32_t, Release, (), (override));
    MOCK_METHOD(int32_t, Open, (uint64_t deviceId, uint8_t interfaceIndex, int &fd), (override));
    MOCK_METHOD(int32_t, Close, (uint64_t deviceId, uint8_t interfaceIndex), (override));
    MOCK_METHOD(int32_t, ReadCapacity10, (uint64_t deviceId, uint8_t interfaceIndex,
        const ScsiPeripheralReadCapacityRequest& request, ScsiPeripheralCapacityInfo& capacityInfo,
        ScsiPeripheralResponse& response), (override));
    MOCK_METHOD(int32_t, TestUnitReady, (uint64_t deviceId, uint8_t interfaceIndex,
        const ScsiPeripheralTestUnitReadyRequest& request, ScsiPeripheralResponse& response), (override));
    MOCK_METHOD(int32_t, Inquiry, (uint64_t deviceId, uint8_t interfaceIndex,
        const ScsiPeripheralInquiryRequest& request, ScsiPeripheralInquiryInfo& inquiryInfo,
        ScsiPeripheralResponse& response), (override));
    MOCK_METHOD(int32_t, RequestSense, (uint64_t deviceId, uint8_t interfaceIndex,
        const ScsiPeripheralRequestSenseRequest& request, ScsiPeripheralResponse& response), (override));
    MOCK_METHOD(int32_t, Read10, (uint64_t deviceId, uint8_t interfaceIndex,
        const ScsiPeripheralIORequest& request, ScsiPeripheralResponse& response), (override));
    MOCK_METHOD(int32_t, Write10, (uint64_t deviceId, uint8_t interfaceIndex,
        const ScsiPeripheralIORequest& request, ScsiPeripheralResponse& response), (override));
    MOCK_METHOD(int32_t, Verify10, (uint64_t deviceId, uint8_t interfaceIndex,
        const ScsiPeripheralVerifyRequest& request, ScsiPeripheralResponse& response), (override));
    MOCK_METHOD(int32_t, SendRequestByCDB, (uint64_t deviceId, uint8_t interfaceIndex,
        const ScsiPeripheralRequest& request, ScsiPeripheralResponse& response), (override));
    MOCK_METHOD(int32_t, ReadCapacity16, (uint64_t deviceId, uint8_t interfaceIndex,
        const ScsiPeripheralReadCapacity16Request& request, ScsiPeripheralCapacity16Info& capacityInfo,
        ScsiPeripheralResponse& response), (override));
    MOCK_METHOD(int32_t, Read16, (uint64_t deviceId, uint8_t interfaceIndex,
        const ScsiPeripheralIO16Request& request, ScsiPeripheralResponse& response), (override));
    MOCK_METHOD(int32_t, Write16, (uint64_t deviceId, uint8_t interfaceIndex,
        const ScsiPeripheralIO16Request& request, ScsiPeripheralResponse& response), (override));
    MOCK_METHOD(int32_t, Verify16, (uint64_t deviceId, uint8_t interfaceIndex,
        const ScsiPeripheralVerify16Request& request, ScsiPeripheralResponse& response), (override));
    MOCK_METHOD(int32_t, SynchronizeCache, (uint64_t deviceId, uint8_t interfaceIndex,
        const ScsiPeripheralSyncCacheRequest& request, ScsiPeripheralResponse& response), (override));
    MOCK_METHOD(int32_t, Unmap, (uint64_t deviceId, uint8_t interfaceIndex,
        const ScsiPeripheralUnmapRequest& request, ScsiPeripheralResponse& response), (override));
    MOCK_METHOD(int32_t, StartStopUnit, (uint64_t deviceId, uint8_t interfaceIndex,
        const ScsiPeripheralStartStopRequest& request, ScsiPeripheralResponse& response), (override));
};

class ScsiPeripheralTest : public testing::Test {
protected:
    void TearDown() override
    {
        OHOS::sptr<IScsiPeripheralDdk> empty;
        SetDdk(empty);
    }
};

HWTEST_F(ScsiPeripheralTest, ReleaseErrorTest, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, Release())
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_SERVICE_ERROR));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    ASSERT_EQ(OH_ScsiPeripheral_Release(), SCSIPERIPHERAL_DDK_SERVICE_ERROR);
}

HWTEST_F(ScsiPeripheralTest, OpenErrorTest001, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, Open(testing::_, testing::_, testing::_))
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_SERVICE_ERROR));
    EXPECT_CALL(*mockDdk, Close(0, 0)).WillOnce(testing::Return(0));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    ScsiPeripheral_Device *dev = nullptr;
    ASSERT_EQ(OH_ScsiPeripheral_Open(0, 0, &dev), SCSIPERIPHERAL_DDK_SERVICE_ERROR);
    ASSERT_EQ(dev, nullptr);
}

HWTEST_F(ScsiPeripheralTest, OpenErrorTest002, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, Open(testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_MEMORY_ERROR));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    ScsiPeripheral_Device *dev = nullptr;
    ASSERT_EQ(OH_ScsiPeripheral_Open(0, 0, &dev), SCSIPERIPHERAL_DDK_MEMORY_ERROR);
}

HWTEST_F(ScsiPeripheralTest, OpenErrorTest003, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, Open(testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_IO_ERROR));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    ScsiPeripheral_Device *dev = nullptr;
    ASSERT_EQ(OH_ScsiPeripheral_Open(0, 0, &dev), SCSIPERIPHERAL_DDK_IO_ERROR);
}

HWTEST_F(ScsiPeripheralTest, CloseErrorTest001, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, Close(testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_SERVICE_ERROR));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    auto dev = NewScsiPeripheralDevice();
    auto original = dev;
    int ret = OH_ScsiPeripheral_Close(&dev);
    EXPECT_EQ(dev, original);
    DeleteScsiPeripheralDevice(&dev);
    ASSERT_EQ(ret, SCSIPERIPHERAL_DDK_SERVICE_ERROR);
}

HWTEST_F(ScsiPeripheralTest, CloseErrorTest002, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, Close(testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_IO_ERROR));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    auto dev = NewScsiPeripheralDevice();
    auto original = dev;
    int ret = OH_ScsiPeripheral_Close(&dev);
    EXPECT_EQ(dev, original);
    DeleteScsiPeripheralDevice(&dev);
    ASSERT_EQ(ret, SCSIPERIPHERAL_DDK_IO_ERROR);
}

HWTEST_F(ScsiPeripheralTest, ReadCapacity10ErrorTest001, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, ReadCapacity10(testing::_, testing::_, testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_SERVICE_ERROR));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    auto dev = NewScsiPeripheralDevice();
    ScsiPeripheral_ReadCapacityRequest request = {0};
    ScsiPeripheral_CapacityInfo capacityInfo = {0};
    ScsiPeripheral_Response response = {{0}};
    int ret = OH_ScsiPeripheral_ReadCapacity10(dev, &request, &capacityInfo, &response);
    DeleteScsiPeripheralDevice(&dev);
    ASSERT_EQ(ret, SCSIPERIPHERAL_DDK_SERVICE_ERROR);
}

HWTEST_F(ScsiPeripheralTest, ReadCapacity10ErrorTest002, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, ReadCapacity10(testing::_, testing::_, testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_IO_ERROR));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    auto dev = NewScsiPeripheralDevice();
    ScsiPeripheral_ReadCapacityRequest request = {0};
    ScsiPeripheral_CapacityInfo capacityInfo = {0};
    ScsiPeripheral_Response response = {{0}};
    int ret = OH_ScsiPeripheral_ReadCapacity10(dev, &request, &capacityInfo, &response);
    DeleteScsiPeripheralDevice(&dev);
    ASSERT_EQ(ret, SCSIPERIPHERAL_DDK_IO_ERROR);
}

HWTEST_F(ScsiPeripheralTest, ReadCapacity10ErrorTest003, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, ReadCapacity10(testing::_, testing::_, testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_MEMORY_ERROR));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    auto dev = NewScsiPeripheralDevice();
    ScsiPeripheral_ReadCapacityRequest request = {0};
    ScsiPeripheral_CapacityInfo capacityInfo = {0};
    ScsiPeripheral_Response response = {{0}};
    int ret = OH_ScsiPeripheral_ReadCapacity10(dev, &request, &capacityInfo, &response);
    DeleteScsiPeripheralDevice(&dev);
    ASSERT_EQ(ret, SCSIPERIPHERAL_DDK_MEMORY_ERROR);
}

HWTEST_F(ScsiPeripheralTest, ReadCapacity10ErrorTest004, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, ReadCapacity10(testing::_, testing::_, testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_TIMEOUT));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    auto dev = NewScsiPeripheralDevice();
    ScsiPeripheral_ReadCapacityRequest request = {0};
    ScsiPeripheral_CapacityInfo capacityInfo = {0};
    ScsiPeripheral_Response response = {{0}};
    int ret = OH_ScsiPeripheral_ReadCapacity10(dev, &request, &capacityInfo, &response);
    DeleteScsiPeripheralDevice(&dev);
    ASSERT_EQ(ret, SCSIPERIPHERAL_DDK_TIMEOUT);
}

HWTEST_F(ScsiPeripheralTest, TestUnitReadyErrorTest001, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, TestUnitReady(testing::_, testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_SERVICE_ERROR));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    auto dev = NewScsiPeripheralDevice();
    ScsiPeripheral_TestUnitReadyRequest request = {0};
    ScsiPeripheral_Response response = {{0}};
    int ret = OH_ScsiPeripheral_TestUnitReady(dev, &request, &response);
    DeleteScsiPeripheralDevice(&dev);
    ASSERT_EQ(ret, SCSIPERIPHERAL_DDK_SERVICE_ERROR);
}

HWTEST_F(ScsiPeripheralTest, TestUnitReadyErrorTest002, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, TestUnitReady(testing::_, testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_IO_ERROR));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    auto dev = NewScsiPeripheralDevice();
    ScsiPeripheral_TestUnitReadyRequest request = {0};
    ScsiPeripheral_Response response = {{0}};
    int ret = OH_ScsiPeripheral_TestUnitReady(dev, &request, &response);
    DeleteScsiPeripheralDevice(&dev);
    ASSERT_EQ(ret, SCSIPERIPHERAL_DDK_IO_ERROR);
}

HWTEST_F(ScsiPeripheralTest, TestUnitReadyErrorTest003, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, TestUnitReady(testing::_, testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_MEMORY_ERROR));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    auto dev = NewScsiPeripheralDevice();
    ScsiPeripheral_TestUnitReadyRequest request = {0};
    ScsiPeripheral_Response response = {{0}};
    int ret = OH_ScsiPeripheral_TestUnitReady(dev, &request, &response);
    DeleteScsiPeripheralDevice(&dev);
    ASSERT_EQ(ret, SCSIPERIPHERAL_DDK_MEMORY_ERROR);
}

HWTEST_F(ScsiPeripheralTest, TestUnitReadyErrorTest004, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, TestUnitReady(testing::_, testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_TIMEOUT));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    auto dev = NewScsiPeripheralDevice();
    ScsiPeripheral_TestUnitReadyRequest request = {0};
    ScsiPeripheral_Response response = {{0}};
    int ret = OH_ScsiPeripheral_TestUnitReady(dev, &request, &response);
    DeleteScsiPeripheralDevice(&dev);
    ASSERT_EQ(ret, SCSIPERIPHERAL_DDK_TIMEOUT);
}

HWTEST_F(ScsiPeripheralTest, InquiryErrorTest001, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, Inquiry(testing::_, testing::_, testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_SERVICE_ERROR));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);

    auto dev = NewScsiPeripheralDevice();
    ScsiPeripheral_InquiryRequest request = {0};
    ScsiPeripheral_InquiryInfo inquiryInfo = {0};
    ScsiPeripheral_DeviceMemMap memMap = {nullptr, TEST_MAP_SIZE, 0, TEST_MAP_SIZE, 0};
    inquiryInfo.data = &memMap;
    ScsiPeripheral_Response response = {{0}};

    int ret = OH_ScsiPeripheral_Inquiry(dev, &request, &inquiryInfo, &response);
    DeleteScsiPeripheralDevice(&dev);
    ASSERT_EQ(ret, SCSIPERIPHERAL_DDK_SERVICE_ERROR);
}

HWTEST_F(ScsiPeripheralTest, InquiryErrorTest002, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, Inquiry(testing::_, testing::_, testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_IO_ERROR));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);

    auto dev = NewScsiPeripheralDevice();
    ScsiPeripheral_InquiryRequest request = {0};
    ScsiPeripheral_InquiryInfo inquiryInfo = {0};
    ScsiPeripheral_DeviceMemMap memMap = {nullptr, TEST_MAP_SIZE, 0, TEST_MAP_SIZE, 0};
    inquiryInfo.data = &memMap;
    ScsiPeripheral_Response response = {{0}};

    int ret = OH_ScsiPeripheral_Inquiry(dev, &request, &inquiryInfo, &response);
    DeleteScsiPeripheralDevice(&dev);
    ASSERT_EQ(ret, SCSIPERIPHERAL_DDK_IO_ERROR);
}

HWTEST_F(ScsiPeripheralTest, InquiryErrorTest003, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, Inquiry(testing::_, testing::_, testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_MEMORY_ERROR));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);

    auto dev = NewScsiPeripheralDevice();
    ScsiPeripheral_InquiryRequest request = {0};
    ScsiPeripheral_InquiryInfo inquiryInfo = {0};
    ScsiPeripheral_DeviceMemMap memMap = {nullptr, TEST_MAP_SIZE, 0, TEST_MAP_SIZE, 0};
    inquiryInfo.data = &memMap;
    ScsiPeripheral_Response response = {{0}};

    int ret = OH_ScsiPeripheral_Inquiry(dev, &request, &inquiryInfo, &response);
    DeleteScsiPeripheralDevice(&dev);
    ASSERT_EQ(ret, SCSIPERIPHERAL_DDK_MEMORY_ERROR);
}

HWTEST_F(ScsiPeripheralTest, InquiryErrorTest004, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, Inquiry(testing::_, testing::_, testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_TIMEOUT));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);

    auto dev = NewScsiPeripheralDevice();
    ScsiPeripheral_InquiryRequest request = {0};
    ScsiPeripheral_InquiryInfo inquiryInfo = {0};
    ScsiPeripheral_DeviceMemMap memMap = {nullptr, TEST_MAP_SIZE, 0, TEST_MAP_SIZE, 0};
    inquiryInfo.data = &memMap;
    ScsiPeripheral_Response response = {{0}};

    int ret = OH_ScsiPeripheral_Inquiry(dev, &request, &inquiryInfo, &response);
    DeleteScsiPeripheralDevice(&dev);
    ASSERT_EQ(ret, SCSIPERIPHERAL_DDK_TIMEOUT);
}

HWTEST_F(ScsiPeripheralTest, RequestSenseErrorTest001, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, RequestSense(testing::_, testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_SERVICE_ERROR));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    auto dev = NewScsiPeripheralDevice();
    ScsiPeripheral_RequestSenseRequest request = {0};
    ScsiPeripheral_Response response = {{0}};
    int ret = OH_ScsiPeripheral_RequestSense(dev, &request, &response);
    DeleteScsiPeripheralDevice(&dev);
    ASSERT_EQ(ret, SCSIPERIPHERAL_DDK_SERVICE_ERROR);
}

HWTEST_F(ScsiPeripheralTest, RequestSenseErrorTest002, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, RequestSense(testing::_, testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_IO_ERROR));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    auto dev = NewScsiPeripheralDevice();
    ScsiPeripheral_RequestSenseRequest request = {0};
    ScsiPeripheral_Response response = {{0}};
    int ret = OH_ScsiPeripheral_RequestSense(dev, &request, &response);
    DeleteScsiPeripheralDevice(&dev);
    ASSERT_EQ(ret, SCSIPERIPHERAL_DDK_IO_ERROR);
}

HWTEST_F(ScsiPeripheralTest, RequestSenseErrorTest003, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, RequestSense(testing::_, testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_MEMORY_ERROR));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    auto dev = NewScsiPeripheralDevice();
    ScsiPeripheral_RequestSenseRequest request = {0};
    ScsiPeripheral_Response response = {{0}};
    int ret = OH_ScsiPeripheral_RequestSense(dev, &request, &response);
    DeleteScsiPeripheralDevice(&dev);
    ASSERT_EQ(ret, SCSIPERIPHERAL_DDK_MEMORY_ERROR);
}

HWTEST_F(ScsiPeripheralTest, RequestSenseErrorTest004, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, RequestSense(testing::_, testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_TIMEOUT));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    auto dev = NewScsiPeripheralDevice();
    ScsiPeripheral_RequestSenseRequest request = {0};
    ScsiPeripheral_Response response = {{0}};
    int ret = OH_ScsiPeripheral_RequestSense(dev, &request, &response);
    DeleteScsiPeripheralDevice(&dev);
    ASSERT_EQ(ret, SCSIPERIPHERAL_DDK_TIMEOUT);
}

HWTEST_F(ScsiPeripheralTest, Read10ErrorTest001, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, Read10(testing::_, testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_SERVICE_ERROR));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    auto dev = NewScsiPeripheralDevice();
    ScsiPeripheral_IORequest request = {0};
    ScsiPeripheral_DeviceMemMap memMap = {nullptr, TEST_MAP_SIZE, 0, TEST_MAP_SIZE, 0};
    request.data = &memMap;
    ScsiPeripheral_Response response = {{0}};
    int ret = OH_ScsiPeripheral_Read10(dev, &request, &response);
    DeleteScsiPeripheralDevice(&dev);
    ASSERT_EQ(ret, SCSIPERIPHERAL_DDK_SERVICE_ERROR);
}

HWTEST_F(ScsiPeripheralTest, Read10ErrorTest002, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, Read10(testing::_, testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_MEMORY_ERROR));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    auto dev = NewScsiPeripheralDevice();
    ScsiPeripheral_IORequest request = {0};
    ScsiPeripheral_DeviceMemMap memMap = {nullptr, TEST_MAP_SIZE, 0, TEST_MAP_SIZE, 0};
    request.data = &memMap;
    ScsiPeripheral_Response response = {{0}};
    int ret = OH_ScsiPeripheral_Read10(dev, &request, &response);
    DeleteScsiPeripheralDevice(&dev);
    ASSERT_EQ(ret, SCSIPERIPHERAL_DDK_MEMORY_ERROR);
}

HWTEST_F(ScsiPeripheralTest, Read10ErrorTest003, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, Read10(testing::_, testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_IO_ERROR));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    auto dev = NewScsiPeripheralDevice();
    ScsiPeripheral_IORequest request = {0};
    ScsiPeripheral_DeviceMemMap memMap = {nullptr, TEST_MAP_SIZE, 0, TEST_MAP_SIZE, 0};
    request.data = &memMap;
    ScsiPeripheral_Response response = {{0}};
    int ret = OH_ScsiPeripheral_Read10(dev, &request, &response);
    DeleteScsiPeripheralDevice(&dev);
    ASSERT_EQ(ret, SCSIPERIPHERAL_DDK_IO_ERROR);
}

HWTEST_F(ScsiPeripheralTest, Read10ErrorTest004, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, Read10(testing::_, testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_TIMEOUT));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    auto dev = NewScsiPeripheralDevice();
    ScsiPeripheral_IORequest request = {0};
    ScsiPeripheral_DeviceMemMap memMap = {nullptr, TEST_MAP_SIZE, 0, TEST_MAP_SIZE, 0};
    request.data = &memMap;
    ScsiPeripheral_Response response = {{0}};
    int ret = OH_ScsiPeripheral_Read10(dev, &request, &response);
    DeleteScsiPeripheralDevice(&dev);
    ASSERT_EQ(ret, SCSIPERIPHERAL_DDK_TIMEOUT);
}

HWTEST_F(ScsiPeripheralTest, Write10ErrorTest001, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, Write10(testing::_, testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_SERVICE_ERROR));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    auto dev = NewScsiPeripheralDevice();
    ScsiPeripheral_IORequest request = {0};
    ScsiPeripheral_DeviceMemMap memMap = {nullptr, TEST_MAP_SIZE, 0, TEST_MAP_SIZE, 0};
    request.data = &memMap;
    ScsiPeripheral_Response response = {{0}};
    int ret = OH_ScsiPeripheral_Write10(dev, &request, &response);
    DeleteScsiPeripheralDevice(&dev);
    ASSERT_EQ(ret, SCSIPERIPHERAL_DDK_SERVICE_ERROR);
}

HWTEST_F(ScsiPeripheralTest, Write10ErrorTest002, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, Write10(testing::_, testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_MEMORY_ERROR));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    auto dev = NewScsiPeripheralDevice();
    ScsiPeripheral_IORequest request = {0};
    ScsiPeripheral_DeviceMemMap memMap = {nullptr, TEST_MAP_SIZE, 0, TEST_MAP_SIZE, 0};
    request.data = &memMap;
    ScsiPeripheral_Response response = {{0}};
    int ret = OH_ScsiPeripheral_Write10(dev, &request, &response);
    DeleteScsiPeripheralDevice(&dev);
    ASSERT_EQ(ret, SCSIPERIPHERAL_DDK_MEMORY_ERROR);
}

HWTEST_F(ScsiPeripheralTest, Write10ErrorTest003, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, Write10(testing::_, testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_IO_ERROR));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    auto dev = NewScsiPeripheralDevice();
    ScsiPeripheral_IORequest request = {0};
    ScsiPeripheral_DeviceMemMap memMap = {nullptr, TEST_MAP_SIZE, 0, TEST_MAP_SIZE, 0};
    request.data = &memMap;
    ScsiPeripheral_Response response = {{0}};
    int ret = OH_ScsiPeripheral_Write10(dev, &request, &response);
    DeleteScsiPeripheralDevice(&dev);
    ASSERT_EQ(ret, SCSIPERIPHERAL_DDK_IO_ERROR);
}

HWTEST_F(ScsiPeripheralTest, Write10ErrorTest004, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, Write10(testing::_, testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_TIMEOUT));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    auto dev = NewScsiPeripheralDevice();
    ScsiPeripheral_IORequest request = {0};
    ScsiPeripheral_DeviceMemMap memMap = {nullptr, TEST_MAP_SIZE, 0, TEST_MAP_SIZE, 0};
    request.data = &memMap;
    ScsiPeripheral_Response response = {{0}};
    int ret = OH_ScsiPeripheral_Write10(dev, &request, &response);
    DeleteScsiPeripheralDevice(&dev);
    ASSERT_EQ(ret, SCSIPERIPHERAL_DDK_TIMEOUT);
}

HWTEST_F(ScsiPeripheralTest, Verify10ErrorTest001, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, Verify10(testing::_, testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_SERVICE_ERROR));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    auto dev = NewScsiPeripheralDevice();
    ScsiPeripheral_VerifyRequest request = {0};
    ScsiPeripheral_Response response = {{0}};
    int ret = OH_ScsiPeripheral_Verify10(dev, &request, &response);
    DeleteScsiPeripheralDevice(&dev);
    ASSERT_EQ(ret, SCSIPERIPHERAL_DDK_SERVICE_ERROR);
}

HWTEST_F(ScsiPeripheralTest, Verify10ErrorTest002, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, Verify10(testing::_, testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_IO_ERROR));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    auto dev = NewScsiPeripheralDevice();
    ScsiPeripheral_VerifyRequest request = {0};
    ScsiPeripheral_Response response = {{0}};
    int ret = OH_ScsiPeripheral_Verify10(dev, &request, &response);
    DeleteScsiPeripheralDevice(&dev);
    ASSERT_EQ(ret, SCSIPERIPHERAL_DDK_IO_ERROR);
}

HWTEST_F(ScsiPeripheralTest, Verify10ErrorTest003, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, Verify10(testing::_, testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_MEMORY_ERROR));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    auto dev = NewScsiPeripheralDevice();
    ScsiPeripheral_VerifyRequest request = {0};
    ScsiPeripheral_Response response = {{0}};
    int ret = OH_ScsiPeripheral_Verify10(dev, &request, &response);
    DeleteScsiPeripheralDevice(&dev);
    ASSERT_EQ(ret, SCSIPERIPHERAL_DDK_MEMORY_ERROR);
}

HWTEST_F(ScsiPeripheralTest, Verify10ErrorTest004, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, Verify10(testing::_, testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_TIMEOUT));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    auto dev = NewScsiPeripheralDevice();
    ScsiPeripheral_VerifyRequest request = {0};
    ScsiPeripheral_Response response = {{0}};
    int ret = OH_ScsiPeripheral_Verify10(dev, &request, &response);
    DeleteScsiPeripheralDevice(&dev);
    ASSERT_EQ(ret, SCSIPERIPHERAL_DDK_TIMEOUT);
}

HWTEST_F(ScsiPeripheralTest, SendRequestByCDBErrorTest001, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, SendRequestByCDB(testing::_, testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_SERVICE_ERROR));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    auto dev = NewScsiPeripheralDevice();
    ScsiPeripheral_Request request = {{0}};
    ScsiPeripheral_DeviceMemMap memMap = {nullptr, TEST_MAP_SIZE, 0, TEST_MAP_SIZE, 0};
    request.data = &memMap;
    request.cdbLength = CDB_LENGTH;
    ScsiPeripheral_Response response = {{0}};
    int ret = OH_ScsiPeripheral_SendRequestByCdb(dev, &request, &response);
    DeleteScsiPeripheralDevice(&dev);
    ASSERT_EQ(ret, SCSIPERIPHERAL_DDK_SERVICE_ERROR);
}

HWTEST_F(ScsiPeripheralTest, SendRequestByCDBErrorTest002, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, SendRequestByCDB(testing::_, testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_MEMORY_ERROR));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    auto dev = NewScsiPeripheralDevice();
    ScsiPeripheral_Request request = {{0}};
    ScsiPeripheral_DeviceMemMap memMap = {nullptr, TEST_MAP_SIZE, 0, TEST_MAP_SIZE, 0};
    request.data = &memMap;
    request.cdbLength = CDB_LENGTH;
    ScsiPeripheral_Response response = {{0}};
    int ret = OH_ScsiPeripheral_SendRequestByCdb(dev, &request, &response);
    DeleteScsiPeripheralDevice(&dev);
    ASSERT_EQ(ret, SCSIPERIPHERAL_DDK_MEMORY_ERROR);
}

HWTEST_F(ScsiPeripheralTest, SendRequestByCDBErrorTest003, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, SendRequestByCDB(testing::_, testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_IO_ERROR));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    auto dev = NewScsiPeripheralDevice();
    ScsiPeripheral_Request request = {{0}};
    ScsiPeripheral_DeviceMemMap memMap = {nullptr, TEST_MAP_SIZE, 0, TEST_MAP_SIZE, 0};
    request.data = &memMap;
    request.cdbLength = CDB_LENGTH;
    ScsiPeripheral_Response response = {{0}};
    int ret = OH_ScsiPeripheral_SendRequestByCdb(dev, &request, &response);
    DeleteScsiPeripheralDevice(&dev);
    ASSERT_EQ(ret, SCSIPERIPHERAL_DDK_IO_ERROR);
}

HWTEST_F(ScsiPeripheralTest, SendRequestByCDBErrorTest004, TestSize.Level1)
{
    auto mockDdk = OHOS::sptr<MockScsiPeripheralDdk>::MakeSptr();
    ASSERT_NE(mockDdk, nullptr);
    EXPECT_CALL(*mockDdk, SendRequestByCDB(testing::_, testing::_, testing::_, testing::_))
        .Times(TEST_TIMES)
        .WillOnce(testing::Return(SCSIPERIPHERAL_DDK_TIMEOUT));
    auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mockDdk);
    SetDdk(ddk);
    auto dev = NewScsiPeripheralDevice();
    ScsiPeripheral_Request request = {{0}};
    ScsiPeripheral_DeviceMemMap memMap = {nullptr, TEST_MAP_SIZE, 0, TEST_MAP_SIZE, 0};
    request.data = &memMap;
    request.cdbLength = CDB_LENGTH;
    ScsiPeripheral_Response response = {{0}};
    int ret = OH_ScsiPeripheral_SendRequestByCdb(dev, &request, &response);
    DeleteScsiPeripheralDevice(&dev);
    ASSERT_EQ(ret, SCSIPERIPHERAL_DDK_TIMEOUT);
}

// 成功请求使用临时后备对象，夹具统一关闭句柄和映射。
class ScsiContractTest : public ScsiPeripheralTest {
  protected:
    OHOS::sptr<testing::NiceMock<MockScsiPeripheralDdk>> mock;
    ScsiPeripheral_Device *device = nullptr;
    ScsiPeripheral_DeviceMemMap *mapping = nullptr;
    ScsiPeripheralResponse reply{};
    int result = 0;
    int fd = -1;

    void SetUp() override {
        mock = OHOS::sptr<testing::NiceMock<MockScsiPeripheralDdk>>::MakeSptr();
        auto ddk = OHOS::sptr<IScsiPeripheralDdk>(mock);
        SetDdk(ddk);
        ON_CALL(*mock, Open(testing::_, testing::_, testing::_)).WillByDefault([this](uint64_t, uint8_t, int &out) {
            char name[] = "/data/local/tmp/scsi_ut_XXXXXX";
            fd = mkstemp(name);
            if (fd < 0)
                return static_cast<int32_t>(SCSIPERIPHERAL_DDK_IO_ERROR);
            unlink(name);
            out = fd;
            return 0;
        });
        ON_CALL(*mock, Close(testing::_, testing::_)).WillByDefault(testing::Return(0));
        ON_CALL(*mock, TestUnitReady(testing::_, testing::_, testing::_, testing::_))
            .WillByDefault([this](uint64_t, uint8_t, const auto &, ScsiPeripheralResponse &response) {
                response = reply;
                return result;
            });
        ON_CALL(*mock, Inquiry(testing::_, testing::_, testing::_, testing::_, testing::_))
            .WillByDefault([this](uint64_t, uint8_t, const auto &, auto &output, ScsiPeripheralResponse &response) {
                response = reply;
                output.deviceType = 0;
                output.idVendor = {'A', 'B'};
                output.idProduct = {'C'};
                output.revProduct = {'1'};
                return result;
            });
        ON_CALL(*mock, ReadCapacity10(testing::_, testing::_, testing::_, testing::_, testing::_))
            .WillByDefault([this](uint64_t, uint8_t, const auto &, auto &output, ScsiPeripheralResponse &response) {
                response = reply;
                output.lbAddress = 0xffffffff;
                output.lbLength = 512;
                return result;
            });
        ON_CALL(*mock, RequestSense(testing::_, testing::_, testing::_, testing::_))
            .WillByDefault([this](uint64_t, uint8_t, const auto &, ScsiPeripheralResponse &response) {
                response = reply;
                return result;
            });
        ON_CALL(*mock, Read10(testing::_, testing::_, testing::_, testing::_))
            .WillByDefault([this](uint64_t, uint8_t, const auto &, ScsiPeripheralResponse &response) {
                response = reply;
                return result;
            });
        ON_CALL(*mock, Write10(testing::_, testing::_, testing::_, testing::_))
            .WillByDefault([this](uint64_t, uint8_t, const auto &, ScsiPeripheralResponse &response) {
                response = reply;
                return result;
            });
        ON_CALL(*mock, Verify10(testing::_, testing::_, testing::_, testing::_))
            .WillByDefault([this](uint64_t, uint8_t, const auto &, ScsiPeripheralResponse &response) {
                response = reply;
                return result;
            });
        ON_CALL(*mock, SendRequestByCDB(testing::_, testing::_, testing::_, testing::_))
            .WillByDefault([this](uint64_t, uint8_t, const auto &, ScsiPeripheralResponse &response) {
                response = reply;
                return result;
            });
        ON_CALL(*mock, ReadCapacity16(testing::_, testing::_, testing::_, testing::_, testing::_))
            .WillByDefault([this](uint64_t, uint8_t, const auto &, auto &output, ScsiPeripheralResponse &response) {
                response = reply;
                output.returnedLba = 0x100000001ULL;
                output.lbLength = 4096;
                return result;
            });
        ON_CALL(*mock, Read16(testing::_, testing::_, testing::_, testing::_))
            .WillByDefault([this](uint64_t, uint8_t, const auto &, ScsiPeripheralResponse &response) {
                response = reply;
                return result;
            });
        ON_CALL(*mock, Write16(testing::_, testing::_, testing::_, testing::_))
            .WillByDefault([this](uint64_t, uint8_t, const auto &, ScsiPeripheralResponse &response) {
                response = reply;
                return result;
            });
        ON_CALL(*mock, Verify16(testing::_, testing::_, testing::_, testing::_))
            .WillByDefault([this](uint64_t, uint8_t, const auto &, ScsiPeripheralResponse &response) {
                response = reply;
                return result;
            });
        ON_CALL(*mock, SynchronizeCache(testing::_, testing::_, testing::_, testing::_))
            .WillByDefault([this](uint64_t, uint8_t, const auto &, ScsiPeripheralResponse &response) {
                response = reply;
                return result;
            });
        ON_CALL(*mock, Unmap(testing::_, testing::_, testing::_, testing::_))
            .WillByDefault([this](uint64_t, uint8_t, const auto &, ScsiPeripheralResponse &response) {
                response = reply;
                return result;
            });
        ON_CALL(*mock, StartStopUnit(testing::_, testing::_, testing::_, testing::_))
            .WillByDefault([this](uint64_t, uint8_t, const auto &, ScsiPeripheralResponse &response) {
                response = reply;
                return result;
            });
    }

    void Open() {
        ASSERT_EQ(OH_ScsiPeripheral_Open(19, 2, &device), SCSIPERIPHERAL_DDK_SUCCESS);
        ASSERT_NE(device, nullptr);
    }

    void TearDown() override {
        if (mapping != nullptr) {
            EXPECT_EQ(OH_ScsiPeripheral_DestroyDeviceMemMap(mapping), SCSIPERIPHERAL_DDK_SUCCESS);
            mapping = nullptr;
        }
        if (device != nullptr) {
            // 测试连接替换后的句柄由夹具按持有的资源清理。
            close(fd);
            DeleteScsiPeripheralDevice(&device);
        }
        ScsiPeripheralTest::TearDown();
    }

    template <class Call, class Request> void CheckRequest(Call call, Request &request) {
        ScsiPeripheral_Response response{};
        EXPECT_EQ(call(nullptr, &request, &response), SCSIPERIPHERAL_DDK_INVALID_PARAMETER);
        EXPECT_EQ(call(device, nullptr, &response), SCSIPERIPHERAL_DDK_INVALID_PARAMETER);
        EXPECT_EQ(call(device, &request, nullptr), SCSIPERIPHERAL_DDK_INVALID_PARAMETER);
        reply.status = 2;
        reply.sbLenWr = 4;
        reply.senseData = {0x72, 5, 0x20, 0};
        reply.transferredLength = 32;
        EXPECT_EQ(call(device, &request, &response), SCSIPERIPHERAL_DDK_SUCCESS);
        EXPECT_EQ(response.status, SCSIPERIPHERAL_STATUS_CHECK_CONDITION_NEEDED);
        EXPECT_EQ(response.sbLenWr, 4);
        EXPECT_EQ(response.senseData[2], 0x20);
        for (int32_t error : {201, 401, 31700001, 31700002, 31700003, 31700004, 31700006, 31700007, -1, 1}) {
            result = error;
            EXPECT_EQ(call(device, &request, &response), error < 0 || error == 1 ? 31700006 : error);
        }
        result = 0;
        OHOS::sptr<IScsiPeripheralDdk> empty;
        SetDdk(empty);
        EXPECT_EQ(call(device, &request, &response), SCSIPERIPHERAL_DDK_INIT_ERROR);
    }
};

HWTEST_F(ScsiContractTest, OpenPublishesValidFdAndCloseClearsHandle, TestSize.Level1) {
    Open();
    EXPECT_GE(fcntl(fd, F_GETFD), 0);
    EXPECT_EQ(OH_ScsiPeripheral_Close(&device), SCSIPERIPHERAL_DDK_SUCCESS);
    EXPECT_EQ(device, nullptr);
    EXPECT_EQ(fcntl(fd, F_GETFD), -1);
    EXPECT_EQ(OH_ScsiPeripheral_Close(&device), SCSIPERIPHERAL_DDK_INVALID_PARAMETER);
    EXPECT_EQ(OH_ScsiPeripheral_Close(nullptr), SCSIPERIPHERAL_DDK_INVALID_PARAMETER);
}

HWTEST_F(ScsiContractTest, MissingOpenFdCompensatesExactlyOnce, TestSize.Level1) {
    EXPECT_CALL(*mock, Open(19, 2, testing::_)).WillOnce(testing::Return(0));
    EXPECT_CALL(*mock, Close(19, 2)).Times(1).WillOnce(testing::Return(31700003));
    EXPECT_EQ(OH_ScsiPeripheral_Open(19, 2, &device), SCSIPERIPHERAL_DDK_SERVICE_ERROR);
    EXPECT_EQ(device, nullptr);
}

HWTEST_F(ScsiContractTest, FailedOpenClosesReceivedFd, TestSize.Level1) {
    char name[] = "/data/local/tmp/scsi_ut_XXXXXX";
    fd = mkstemp(name);
    ASSERT_GE(fd, 0);
    unlink(name);
    EXPECT_CALL(*mock, Open(19, 2, testing::_)).WillOnce([this](uint64_t, uint8_t, int &out) {
        out = fd;
        return 31700003;
    });
    EXPECT_CALL(*mock, Close(testing::_, testing::_)).Times(0);
    EXPECT_EQ(OH_ScsiPeripheral_Open(19, 2, &device), SCSIPERIPHERAL_DDK_IO_ERROR);
    EXPECT_EQ(fcntl(fd, F_GETFD), -1);
    EXPECT_EQ(device, nullptr);
}

HWTEST_F(ScsiContractTest, CloseFailureRetainsHandleForRetry, TestSize.Level1) {
    Open();
    auto original = device;
    EXPECT_CALL(*mock, Close(19, 2)).WillOnce(testing::Return(31700006)).WillOnce(testing::Return(31700007));
    EXPECT_EQ(OH_ScsiPeripheral_Close(&device), SCSIPERIPHERAL_DDK_SERVICE_ERROR);
    EXPECT_EQ(device, original);
    EXPECT_GE(fcntl(fd, F_GETFD), 0);
    EXPECT_EQ(OH_ScsiPeripheral_Close(&device), SCSIPERIPHERAL_DDK_SUCCESS);
    EXPECT_EQ(device, nullptr);
    EXPECT_EQ(fcntl(fd, F_GETFD), -1);
}

HWTEST_F(ScsiContractTest, ReplacedConnectionRejectsOldHandle, TestSize.Level1) {
    Open();
    auto replacement = OHOS::sptr<IScsiPeripheralDdk>(mock);
    SetDdk(replacement);
    ScsiPeripheral_TestUnitReadyRequest request{};
    ScsiPeripheral_Response response{};
    EXPECT_CALL(*mock, TestUnitReady(testing::_, testing::_, testing::_, testing::_)).Times(0);
    EXPECT_EQ(OH_ScsiPeripheral_TestUnitReady(device, &request, &response), SCSIPERIPHERAL_DDK_SERVICE_ERROR);
    EXPECT_EQ(OH_ScsiPeripheral_Close(&device), SCSIPERIPHERAL_DDK_SERVICE_ERROR);
}

HWTEST_F(ScsiContractTest, ReleaseClearsProxyAfterFailure, TestSize.Level1) {
    EXPECT_CALL(*mock, Release()).WillOnce(testing::Return(-1));
    EXPECT_EQ(OH_ScsiPeripheral_Release(), SCSIPERIPHERAL_DDK_SERVICE_ERROR);
    EXPECT_EQ(OH_ScsiPeripheral_Release(), SCSIPERIPHERAL_DDK_INIT_ERROR);
    EXPECT_EQ(OH_ScsiPeripheral_Open(19, 2, &device), SCSIPERIPHERAL_DDK_INIT_ERROR);
    EXPECT_EQ(device, nullptr);
}

HWTEST_F(ScsiContractTest, InitAndReleaseUseCurrentModuleProxy, TestSize.Level1) {
    EXPECT_CALL(*mock, Init()).WillOnce(testing::Return(0)).WillOnce(testing::Return(201));
    EXPECT_EQ(OH_ScsiPeripheral_Init(), SCSIPERIPHERAL_DDK_SUCCESS);
    EXPECT_EQ(OH_ScsiPeripheral_Init(), SCSIPERIPHERAL_DDK_NO_PERM);
    EXPECT_EQ(OH_ScsiPeripheral_Release(), SCSIPERIPHERAL_DDK_SUCCESS);
}

HWTEST_F(ScsiContractTest, MappingLifecycleAndInvalidSizes, TestSize.Level1) {
    Open();
    EXPECT_EQ(OH_ScsiPeripheral_CreateDeviceMemMap(nullptr, 64, &mapping), 401);
    EXPECT_EQ(OH_ScsiPeripheral_CreateDeviceMemMap(device, 64, nullptr), 401);
    EXPECT_EQ(OH_ScsiPeripheral_CreateDeviceMemMap(device, 0, &mapping), 401);
    if (sizeof(size_t) > sizeof(uint32_t)) {
        EXPECT_EQ(OH_ScsiPeripheral_CreateDeviceMemMap(device, static_cast<size_t>(UINT32_MAX) + 1, &mapping), 401);
    }
    EXPECT_EQ(OH_ScsiPeripheral_DestroyDeviceMemMap(nullptr), 401);
    ASSERT_EQ(OH_ScsiPeripheral_CreateDeviceMemMap(device, 131072, &mapping), 31700000);
    EXPECT_EQ(mapping->size, 131072U);
    EXPECT_EQ(mapping->offset, 0U);
    EXPECT_EQ(mapping->bufferLength, 131072U);
    EXPECT_EQ(mapping->transferredLength, 0U);
    mapping->address[131071] = 0xa5;
    EXPECT_EQ(mapping->address[131071], 0xa5);
    EXPECT_EQ(OH_ScsiPeripheral_DestroyDeviceMemMap(mapping), 31700000);
    mapping = nullptr;
    EXPECT_GE(fcntl(fd, F_GETFD), 0);
    close(fd);
    EXPECT_EQ(OH_ScsiPeripheral_CreateDeviceMemMap(device, 64, &mapping), SCSIPERIPHERAL_DDK_IO_ERROR);
}

HWTEST_F(ScsiContractTest, InvalidSenseLengthPreservesResponseAndTransferLength, TestSize.Level1) {
    Open();
    ScsiPeripheral_DeviceMemMap range{nullptr, 64, 4, 32, 17};
    ScsiPeripheral_IORequest request{};
    request.data = &range;
    ScsiPeripheral_Response response{};
    response.duration = 1234;
    reply.sbLenWr = 5;
    reply.senseData = {1, 2};
    EXPECT_EQ(OH_ScsiPeripheral_Read10(device, &request, &response), SCSIPERIPHERAL_DDK_MEMORY_ERROR);
    EXPECT_EQ(range.transferredLength, 17U);
    EXPECT_EQ(response.duration, 1234U);
    reply.sbLenWr = 253;
    reply.senseData.resize(253);
    EXPECT_EQ(OH_ScsiPeripheral_Read10(device, &request, &response), SCSIPERIPHERAL_DDK_MEMORY_ERROR);
    EXPECT_EQ(range.transferredLength, 17U);
    reply.sbLenWr = 0;
    reply.transferredLength = 7;
    ASSERT_EQ(OH_ScsiPeripheral_Read10(device, &request, &response), 31700000);
    EXPECT_EQ(range.transferredLength, 7U);
    EXPECT_EQ(response.sbLenWr, 0);
}

HWTEST_F(ScsiContractTest, TestUnitReadyResponseAndParameterBranches, TestSize.Level1) {
    Open();
    ScsiPeripheral_TestUnitReadyRequest request{};
    CheckRequest(OH_ScsiPeripheral_TestUnitReady, request);
}

HWTEST_F(ScsiContractTest, RequestSenseResponseAndParameterBranches, TestSize.Level1) {
    Open();
    ScsiPeripheral_RequestSenseRequest request{};
    CheckRequest(OH_ScsiPeripheral_RequestSense, request);
}

HWTEST_F(ScsiContractTest, Read10ResponseAndParameterBranches, TestSize.Level1) {
    Open();
    ScsiPeripheral_IORequest request{};
    ScsiPeripheral_Response response{};
    EXPECT_EQ(OH_ScsiPeripheral_Read10(device, &request, &response), 401);
    ScsiPeripheral_DeviceMemMap range{nullptr, 0, 16, 32, 0};
    request.data = &range;
    EXPECT_EQ(OH_ScsiPeripheral_Read10(device, &request, &response), 401);
    ScsiPeripheral_DeviceMemMap valid{nullptr, 64, 16, 32, 0};
    request.data = &valid;
    CheckRequest(OH_ScsiPeripheral_Read10, request);
}

HWTEST_F(ScsiContractTest, Write10ResponseAndParameterBranches, TestSize.Level1) {
    Open();
    ScsiPeripheral_IORequest request{};
    ScsiPeripheral_Response response{};
    EXPECT_EQ(OH_ScsiPeripheral_Write10(device, &request, &response), 401);
    ScsiPeripheral_DeviceMemMap range{nullptr, 0, 16, 32, 0};
    request.data = &range;
    EXPECT_EQ(OH_ScsiPeripheral_Write10(device, &request, &response), 401);
    ScsiPeripheral_DeviceMemMap valid{nullptr, 64, 16, 32, 0};
    request.data = &valid;
    CheckRequest(OH_ScsiPeripheral_Write10, request);
}

HWTEST_F(ScsiContractTest, Verify10ResponseAndParameterBranches, TestSize.Level1) {
    Open();
    ScsiPeripheral_VerifyRequest request{};
    CheckRequest(OH_ScsiPeripheral_Verify10, request);
}

HWTEST_F(ScsiContractTest, Read16ResponseAndParameterBranches, TestSize.Level1) {
    Open();
    ScsiPeripheral_IO16Request request{};
    ScsiPeripheral_Response response{};
    EXPECT_EQ(OH_ScsiPeripheral_Read16(device, &request, &response), 401);
    ScsiPeripheral_DeviceMemMap range{nullptr, 0, 16, 32, 0};
    request.data = &range;
    EXPECT_EQ(OH_ScsiPeripheral_Read16(device, &request, &response), 401);
    ScsiPeripheral_DeviceMemMap valid{nullptr, 64, 16, 32, 0};
    request.data = &valid;
    CheckRequest(OH_ScsiPeripheral_Read16, request);
}

HWTEST_F(ScsiContractTest, Write16ResponseAndParameterBranches, TestSize.Level1) {
    Open();
    ScsiPeripheral_IO16Request request{};
    ScsiPeripheral_Response response{};
    EXPECT_EQ(OH_ScsiPeripheral_Write16(device, &request, &response), 401);
    ScsiPeripheral_DeviceMemMap range{nullptr, 0, 16, 32, 0};
    request.data = &range;
    EXPECT_EQ(OH_ScsiPeripheral_Write16(device, &request, &response), 401);
    ScsiPeripheral_DeviceMemMap valid{nullptr, 64, 16, 32, 0};
    request.data = &valid;
    CheckRequest(OH_ScsiPeripheral_Write16, request);
}

HWTEST_F(ScsiContractTest, Verify16ResponseAndParameterBranches, TestSize.Level1) {
    Open();
    ScsiPeripheral_Verify16Request request{};
    CheckRequest(OH_ScsiPeripheral_Verify16, request);
}

HWTEST_F(ScsiContractTest, SynchronizeCacheResponseAndParameterBranches, TestSize.Level1) {
    Open();
    ScsiPeripheral_SyncCacheRequest request{};
    CheckRequest(OH_ScsiPeripheral_SynchronizeCache, request);
}

HWTEST_F(ScsiContractTest, UnmapResponseAndParameterBranches, TestSize.Level1) {
    Open();
    ScsiPeripheral_UnmapRequest request{};
    ScsiPeripheral_Response response{};
    EXPECT_EQ(OH_ScsiPeripheral_Unmap(device, &request, &response), 401);
    ScsiPeripheral_DeviceMemMap range{nullptr, 0, 16, 32, 0};
    request.paramList = &range;
    EXPECT_EQ(OH_ScsiPeripheral_Unmap(device, &request, &response), 401);
    ScsiPeripheral_DeviceMemMap valid{nullptr, 64, 16, 32, 0};
    request.paramList = &valid;
    CheckRequest(OH_ScsiPeripheral_Unmap, request);
}

HWTEST_F(ScsiContractTest, StartStopUnitResponseAndParameterBranches, TestSize.Level1) {
    Open();
    ScsiPeripheral_StartStopRequest request{};
    CheckRequest(OH_ScsiPeripheral_StartStopUnit, request);
}

HWTEST_F(ScsiContractTest, SendRequestByCdbResponseAndParameterBranches, TestSize.Level1) {
    Open();
    ScsiPeripheral_Request request{};
    ScsiPeripheral_Response response{};
    EXPECT_EQ(OH_ScsiPeripheral_SendRequestByCdb(device, &request, &response), 401);
    ScsiPeripheral_DeviceMemMap range{nullptr, 0, 16, 32, 0};
    request.data = &range;
    request.cdbLength = 1;
    request.dataTransferDirection = -3;
    EXPECT_EQ(OH_ScsiPeripheral_SendRequestByCdb(device, &request, &response), 401);
    ScsiPeripheral_DeviceMemMap valid{nullptr, 64, 16, 32, 0};
    request.data = &valid;
    CheckRequest(OH_ScsiPeripheral_SendRequestByCdb, request);
}

HWTEST_F(ScsiContractTest, ReadWrite16PreserveWideAddressAndMappedRange, TestSize.Level1) {
    Open();
    ScsiPeripheral_DeviceMemMap range{nullptr, 131072, 1024, 65536, 0};
    ScsiPeripheral_IO16Request request{0x100000002ULL, 128, 3, 8, 4, &range, 4321};
    EXPECT_CALL(*mock, Read16(19, 2, testing::_, testing::_))
        .WillOnce([](uint64_t, uint8_t, const ScsiPeripheralIO16Request &in, ScsiPeripheralResponse &out) {
            EXPECT_EQ(in.lbAddress, 0x100000002ULL);
            EXPECT_EQ(in.transferLength, 128U);
            EXPECT_EQ(in.memMapSize, 131072U);
            EXPECT_EQ(in.offset, 1024U);
            EXPECT_EQ(in.bufferLength, 65536U);
            EXPECT_EQ(in.timeout, 4321U);
            EXPECT_EQ(in.byte14, 4U);
            out = {};
            out.transferredLength = 65024;
            return 0;
        });
    ScsiPeripheral_Response response{};
    EXPECT_EQ(OH_ScsiPeripheral_Read16(device, &request, &response), 31700000);
    EXPECT_EQ(range.transferredLength, 65024U);
}

HWTEST_F(ScsiContractTest, UnmapPreservesActualParameterListRange, TestSize.Level1) {
    Open();
    ScsiPeripheral_DeviceMemMap range{nullptr, 131072, 1024, 24, 0};
    ScsiPeripheral_UnmapRequest request{1, 2, &range, 3456};
    EXPECT_CALL(*mock, Unmap(19, 2, testing::_, testing::_))
        .WillOnce([](uint64_t, uint8_t, const ScsiPeripheralUnmapRequest &in, ScsiPeripheralResponse &out) {
            EXPECT_EQ(in.memMapSize, 131072U);
            EXPECT_EQ(in.offset, 1024U);
            EXPECT_EQ(in.bufferLength, 24U);
            EXPECT_EQ(in.byte1, 1U);
            EXPECT_EQ(in.control, 2U);
            EXPECT_EQ(in.timeout, 3456U);
            out = {};
            out.transferredLength = 24;
            return 0;
        });
    ScsiPeripheral_Response response{};
    EXPECT_EQ(OH_ScsiPeripheral_Unmap(device, &request, &response), 31700000);
    EXPECT_EQ(range.transferredLength, 24U);
}

HWTEST_F(ScsiContractTest, GenericCdbLengthAndNoDataBranches, TestSize.Level1) {
    Open();
    ScsiPeripheral_DeviceMemMap range{nullptr, 0, 0, 0, 9};
    ScsiPeripheral_Request request{};
    request.data = &range;
    request.dataTransferDirection = -1;
    ScsiPeripheral_Response response{};
    EXPECT_EQ(OH_ScsiPeripheral_SendRequestByCdb(device, &request, &response), 401);
    request.cdbLength = 17;
    EXPECT_EQ(OH_ScsiPeripheral_SendRequestByCdb(device, &request, &response), 401);
    request.cdbLength = 6;
    request.commandDescriptorBlock[0] = 0;
    reply.transferredLength = 0;
    EXPECT_CALL(*mock, SendRequestByCDB(19, 2, testing::_, testing::_))
        .WillOnce([](uint64_t, uint8_t, const ScsiPeripheralRequest &in, ScsiPeripheralResponse &out) {
            EXPECT_EQ(in.commandDescriptorBlock.size(), 6U);
            EXPECT_EQ(in.memMapSize, 0U);
            EXPECT_EQ(in.bufferLength, 0U);
            out = {};
            return 0;
        });
    EXPECT_EQ(OH_ScsiPeripheral_SendRequestByCdb(device, &request, &response), 31700000);
    EXPECT_EQ(range.transferredLength, 0U);
}

HWTEST_F(ScsiContractTest, InquiryIdentityLengthsAndValidReply, TestSize.Level1) {
    Open();
    ScsiPeripheral_DeviceMemMap range{nullptr, 256, 16, 64, 0};
    ScsiPeripheral_InquiryRequest request{0, 36, 0, 0, 5000};
    ScsiPeripheral_InquiryInfo info{};
    info.data = &range;
    ScsiPeripheral_Response response{};
    EXPECT_EQ(OH_ScsiPeripheral_Inquiry(nullptr, &request, &info, &response), 401);
    EXPECT_EQ(OH_ScsiPeripheral_Inquiry(device, nullptr, &info, &response), 401);
    EXPECT_EQ(OH_ScsiPeripheral_Inquiry(device, &request, nullptr, &response), 401);
    EXPECT_EQ(OH_ScsiPeripheral_Inquiry(device, &request, &info, nullptr), 401);
    info.data = nullptr;
    EXPECT_EQ(OH_ScsiPeripheral_Inquiry(device, &request, &info, &response), 401);
    info.data = &range;
    reply.transferredLength = 36;
    ASSERT_EQ(OH_ScsiPeripheral_Inquiry(device, &request, &info, &response), 31700000);
    EXPECT_STREQ(info.idVendor, "AB");
    EXPECT_STREQ(info.idProduct, "C");
    EXPECT_STREQ(info.revProduct, "1");
    EXPECT_EQ(range.transferredLength, 36U);
    for (int oversized : {0, 1, 2}) {
        EXPECT_CALL(*mock, Inquiry(19, 2, testing::_, testing::_, testing::_))
            .WillOnce([oversized](uint64_t, uint8_t, const auto &, ScsiPeripheralInquiryInfo &out,
                                  ScsiPeripheralResponse &rsp) {
                out = {};
                rsp = {};
                (oversized == 0 ? out.idVendor : oversized == 1 ? out.idProduct : out.revProduct).resize(100);
                return 0;
            });
        EXPECT_EQ(OH_ScsiPeripheral_Inquiry(device, &request, &info, &response), 31700001);
    }
    testing::Mock::VerifyAndClearExpectations(mock.GetRefPtr());
    reply.sbLenWr = 5;
    reply.senseData.clear();
    EXPECT_EQ(OH_ScsiPeripheral_Inquiry(device, &request, &info, &response), 31700001);
    OHOS::sptr<IScsiPeripheralDdk> empty;
    SetDdk(empty);
    EXPECT_EQ(OH_ScsiPeripheral_Inquiry(device, &request, &info, &response), 31700005);
}

HWTEST_F(ScsiContractTest, CapacityOutputsRequireEnoughActualBytes, TestSize.Level1) {
    Open();
    ScsiPeripheral_ReadCapacityRequest request10{};
    ScsiPeripheral_ReadCapacity16Request request16{};
    ScsiPeripheral_CapacityInfo out10{17, 18};
    ScsiPeripheral_Capacity16Info out16{19, 20};
    ScsiPeripheral_Response response{};
    EXPECT_EQ(OH_ScsiPeripheral_ReadCapacity10(nullptr, &request10, &out10, &response), 401);
    EXPECT_EQ(OH_ScsiPeripheral_ReadCapacity10(device, nullptr, &out10, &response), 401);
    EXPECT_EQ(OH_ScsiPeripheral_ReadCapacity10(device, &request10, nullptr, &response), 401);
    EXPECT_EQ(OH_ScsiPeripheral_ReadCapacity10(device, &request10, &out10, nullptr), 401);
    EXPECT_EQ(OH_ScsiPeripheral_ReadCapacity16(nullptr, &request16, &out16, &response), 401);
    EXPECT_EQ(OH_ScsiPeripheral_ReadCapacity16(device, nullptr, &out16, &response), 401);
    EXPECT_EQ(OH_ScsiPeripheral_ReadCapacity16(device, &request16, nullptr, &response), 401);
    EXPECT_EQ(OH_ScsiPeripheral_ReadCapacity16(device, &request16, &out16, nullptr), 401);
    reply.transferredLength = 7;
    EXPECT_EQ(OH_ScsiPeripheral_ReadCapacity10(device, &request10, &out10, &response), 31700000);
    EXPECT_EQ(out10.lbAddress, 17U);
    EXPECT_EQ(out10.lbLength, 18U);
    reply.transferredLength = 8;
    EXPECT_EQ(OH_ScsiPeripheral_ReadCapacity10(device, &request10, &out10, &response), 31700000);
    EXPECT_EQ(out10.lbAddress, UINT32_MAX);
    EXPECT_EQ(out10.lbLength, 512U);
    reply.transferredLength = 11;
    EXPECT_EQ(OH_ScsiPeripheral_ReadCapacity16(device, &request16, &out16, &response), 31700000);
    EXPECT_EQ(out16.returnedLba, 19U);
    reply.transferredLength = 12;
    EXPECT_EQ(OH_ScsiPeripheral_ReadCapacity16(device, &request16, &out16, &response), 31700000);
    EXPECT_EQ(out16.returnedLba, 0x100000001ULL);
    EXPECT_EQ(out16.lbLength, 4096U);
    result = 31700004;
    EXPECT_EQ(OH_ScsiPeripheral_ReadCapacity16(device, &request16, &out16, &response), 31700004);
    result = 0;
    reply.sbLenWr = 1;
    reply.senseData.clear();
    EXPECT_EQ(OH_ScsiPeripheral_ReadCapacity10(device, &request10, &out10, &response), 31700001);
    EXPECT_EQ(OH_ScsiPeripheral_ReadCapacity16(device, &request16, &out16, &response), 31700001);
    OHOS::sptr<IScsiPeripheralDdk> empty;
    SetDdk(empty);
    EXPECT_EQ(OH_ScsiPeripheral_ReadCapacity10(device, &request10, &out10, &response), 31700005);
    EXPECT_EQ(OH_ScsiPeripheral_ReadCapacity16(device, &request16, &out16, &response), 31700005);
}

HWTEST_F(ScsiPeripheralTest, SenseParserFormatAndDescriptorBoundaries, TestSize.Level1) {
    uint8_t data[32]{};
    ScsiPeripheral_BasicSenseInfo info{};
    EXPECT_EQ(OH_ScsiPeripheral_ParseBasicSenseInfo(nullptr, 8, &info), 401);
    EXPECT_EQ(OH_ScsiPeripheral_ParseBasicSenseInfo(data, 0, &info), 401);
    EXPECT_EQ(OH_ScsiPeripheral_ParseBasicSenseInfo(data, 8, nullptr), 401);
    EXPECT_EQ(OH_ScsiPeripheral_ParseBasicSenseInfo(data, 8, &info), 401);
    for (uint8_t code : {0x70, 0x71}) {
        data[0] = code;
        EXPECT_EQ(OH_ScsiPeripheral_ParseBasicSenseInfo(data, 17, &info), 401);
        EXPECT_EQ(OH_ScsiPeripheral_ParseBasicSenseInfo(data, 18, &info), 31700000);
        data[0] |= 0x80;
        data[3] = 0x12;
        data[6] = 0x34;
        data[8] = 0x56;
        data[15] = 0x80;
        data[17] = 0x78;
        EXPECT_EQ(OH_ScsiPeripheral_ParseBasicSenseInfo(data, 18, &info), 31700000);
        EXPECT_TRUE(info.valid);
        EXPECT_EQ(info.information, 0x12000034ULL);
        EXPECT_TRUE(info.sksv);
    }
    for (uint8_t code : {0x72, 0x73}) {
        std::memset(data, 0, sizeof(data));
        data[0] = code;
        EXPECT_EQ(OH_ScsiPeripheral_ParseBasicSenseInfo(data, 7, &info), 401);
        EXPECT_EQ(OH_ScsiPeripheral_ParseBasicSenseInfo(data, 8, &info), 31700000);
        data[7] = 24;
        EXPECT_EQ(OH_ScsiPeripheral_ParseBasicSenseInfo(data, 9, &info), 31700000);
        data[8] = 99;
        data[9] = 0;
        EXPECT_EQ(OH_ScsiPeripheral_ParseBasicSenseInfo(data, 10, &info), 31700000);
        data[9] = 20;
        EXPECT_EQ(OH_ScsiPeripheral_ParseBasicSenseInfo(data, 10, &info), 31700000);
        for (uint8_t type : {0, 1, 2}) {
            data[8] = type;
            data[9] = 0;
            EXPECT_EQ(OH_ScsiPeripheral_ParseBasicSenseInfo(data, 32, &info), 31700000);
            data[9] = type == 2 ? 6 : 10;
            data[10] = 0x80;
            data[12] = 0x80;
            data[19] = 0x34;
            EXPECT_EQ(OH_ScsiPeripheral_ParseBasicSenseInfo(data, 32, &info), 31700000);
        }
    }
}


// 扩展传入的 SCSI 设备标识和接口号在打开、业务及关闭时保持一致。
HWTEST_F(ScsiContractTest, BoundDeviceIdentityIsPreservedAcrossCalls, TestSize.Level1)
{
    constexpr uint64_t boundDevice = (uint64_t{8} << 32) | 2;
    constexpr uint8_t boundInterface = 3;
    EXPECT_CALL(*mock, Open(boundDevice, boundInterface, testing::_)).Times(1);
    ASSERT_EQ(OH_ScsiPeripheral_Open(boundDevice, boundInterface, &device), SCSIPERIPHERAL_DDK_SUCCESS);
    ASSERT_NE(device, nullptr);
    EXPECT_CALL(*mock, TestUnitReady(boundDevice, boundInterface, testing::_, testing::_)).Times(1);
    ScsiPeripheral_TestUnitReadyRequest request{};
    ScsiPeripheral_Response response{};
    EXPECT_EQ(OH_ScsiPeripheral_TestUnitReady(device, &request, &response), SCSIPERIPHERAL_DDK_SUCCESS);
    EXPECT_CALL(*mock, Close(boundDevice, boundInterface)).Times(1);
    EXPECT_EQ(OH_ScsiPeripheral_Close(&device), SCSIPERIPHERAL_DDK_SUCCESS);
    EXPECT_EQ(device, nullptr);
}

} // 测试命名空间
