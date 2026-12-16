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

#include <ipc_object_stub.h>
#include <iproxy_broker.h>

#include "blockstorage_test_support.h"
#include "v1_0/block_storage_peripheral_ddk_service.h"

namespace Hdi = OHOS::HDI::Usb::BlockstorageDdk::V1_0;
namespace OHOS::HDI::Usb::BlockstorageDdk::V1_0
{
class TestBlockStorageDdk : public IBlockStoragePeripheralDdk
{
public:
    static OHOS::sptr<TestBlockStorageDdk> Get();
};
static OHOS::sptr<TestBlockStorageDdk> selected;
OHOS::sptr<TestBlockStorageDdk> TestBlockStorageDdk::Get()
{
    return selected;
}
}  // namespace OHOS::HDI::Usb::BlockstorageDdk::V1_0
namespace OHOS::HDI
{
class BlockStorageRemote : public OHOS::IPCObjectStub
{
public:
    int32_t OnRemoteRequest(uint32_t, OHOS::MessageParcel&, OHOS::MessageParcel&, OHOS::MessageOption&) override
    {
        return 0;
    }
    bool AddDeathRecipient(const OHOS::sptr<OHOS::IRemoteObject::DeathRecipient>& recipient) override
    {
        recipient_ = recipient;
        return acceptRecipient;
    }
    bool RemoveDeathRecipient(const OHOS::sptr<OHOS::IRemoteObject::DeathRecipient>&) override
    {
        recipient_ = nullptr;
        return true;
    }
    bool acceptRecipient = true;

private:
    OHOS::sptr<OHOS::IRemoteObject::DeathRecipient> recipient_;
};
static OHOS::sptr<OHOS::IRemoteObject> testRemote;
template <class T>
OHOS::sptr<OHOS::IRemoteObject> BlockStorageTestCast(const OHOS::sptr<T>&)
{
    return testRemote;
}
}  // namespace OHOS::HDI
#define IBlockStoragePeripheralDdk TestBlockStorageDdk
#define hdi_objcast BlockStorageTestCast
#include "blockstorage_ddk_api.cpp"
#undef IBlockStoragePeripheralDdk
#undef hdi_objcast
#undef open
#undef close
#undef dup
#undef fcntl
#undef mkstemp
#undef unlink
#undef ftruncate
#undef fstat
#undef mmap
#undef munmap
#undef ioctl
#undef memcpy_s
#undef memset_s

using namespace testing;
using namespace testing::ext;
namespace
{
class MockBlockStorageDdk : public Hdi::TestBlockStorageDdk
{
public:
    MOCK_METHOD(int32_t, Init, (), (override));
    MOCK_METHOD(int32_t, Release, (), (override));
    MOCK_METHOD(int32_t, Open, (uint64_t, int&), (override));
    MOCK_METHOD(int32_t, Close, (uint64_t), (override));
    MOCK_METHOD(int32_t, GetDeviceInfo, (uint64_t, Hdi::BlockStorageDeviceInfo&), (override));
    MOCK_METHOD(int32_t, ReadCapacity, (uint64_t, uint64_t&, uint32_t&, Hdi::BlockStorageResponse&), (override));
    MOCK_METHOD(int32_t, Read, (uint64_t, const Hdi::BlockStorageIORequest&, Hdi::BlockStorageResponse&), (override));
    MOCK_METHOD(int32_t, Write, (uint64_t, const Hdi::BlockStorageIORequest&, Hdi::BlockStorageResponse&), (override));
    MOCK_METHOD(int32_t, Sync, (uint64_t, Hdi::BlockStorageResponse&), (override));
    MOCK_METHOD(int32_t, Discard, (uint64_t, uint64_t, uint32_t, Hdi::BlockStorageResponse&), (override));
    MOCK_METHOD(int32_t, SendSecurityCommand,
                (uint64_t, bool, uint8_t, uint16_t, bool, uint32_t, uint32_t, uint32_t, Hdi::BlockStorageResponse&),
                (override));
    MOCK_METHOD(int32_t, GetLastError, (uint64_t, Hdi::BlockStorageErrorDetail&), (override));
    MOCK_METHOD(int32_t, Eject, (uint64_t, Hdi::BlockStorageResponse&), (override));
    MOCK_METHOD(int32_t, StartStopUnit,
                (uint64_t, const Hdi::BlockStorageStartStopRequest&, Hdi::BlockStorageResponse&), (override));
};
class BlockStorageDdkTest : public Test
{
protected:
    void SetUp() override
    {
        BlockStorageTest::Reset();
        mock_ = new StrictMock<MockBlockStorageDdk>();
        Hdi::selected = mock_;
        OHOS::HDI::testRemote = new OHOS::HDI::BlockStorageRemote();
        g_connection = std::make_shared<BlockStorageConnection>();
        g_ddk = mock_;
        dev_ = NewBlockStorageDevice();
        ASSERT_NE(dev_, nullptr);
        dev_->connection = g_connection;
        dev_->deviceId = 17;
        dev_->memMapFd = BlockStorageTest::NewFd();
        dev_->blockSize = 512;
        map_ = new BlockStorage_DeviceMemMap{data_.data(), data_.size(), 512, 512, 0};
    }
    void TearDown() override
    {
        delete map_;
        if (dev_)
        {
            BlockStorageTest::Close(dev_->memMapFd);
            delete dev_;
        }
        g_ddk = nullptr;
        g_connection.reset();
        Hdi::selected = nullptr;
        OHOS::HDI::testRemote = nullptr;
        mock_ = nullptr;
        EXPECT_TRUE(BlockStorageTest::env.files.empty());
        EXPECT_TRUE(BlockStorageTest::env.maps.empty());
    }
    void ErrorDetail(int code = OH_BLOCKSTORAGE_DDK_IO_ERROR)
    {
        EXPECT_CALL(*mock_, GetLastError(17, _))
            .WillOnce(Invoke(
                [code](uint64_t, Hdi::BlockStorageErrorDetail& out)
                {
                    out = {};
                    out.errorCode = code;
                    out.senseKey = 5;
                    return 0;
                }));
    }
    OHOS::sptr<StrictMock<MockBlockStorageDdk>> mock_;
    BlockStorage_Device* dev_ = nullptr;
    BlockStorage_DeviceMemMap* map_ = nullptr;
    std::array<uint8_t, 2048> data_{};
    BlockStorage_Response response_{};
};

HWTEST_F(BlockStorageDdkTest, InitAndReleaseResults, TestSize.Level1)
{
    for (int code : std::initializer_list<int>{0, 201, 401, OH_BLOCKSTORAGE_DDK_IO_ERROR, -3})
    {
        g_connection = std::make_shared<BlockStorageConnection>();
        g_ddk = mock_;
        EXPECT_CALL(*mock_, Init()).WillOnce(Return(code));
        EXPECT_EQ(OH_BlockStorage_Init(), code < 0 ? OH_BLOCKSTORAGE_DDK_SERVICE_ERROR : code);
        EXPECT_CALL(*mock_, Release()).WillOnce(Return(code));
        EXPECT_EQ(OH_BlockStorage_Release(), code < 0 ? OH_BLOCKSTORAGE_DDK_SERVICE_ERROR : code);
        EXPECT_EQ(g_ddk, nullptr);
    }
    EXPECT_EQ(OH_BlockStorage_Release(), OH_BLOCKSTORAGE_DDK_INIT_ERROR);
}
HWTEST_F(BlockStorageDdkTest, InitNewConnectionAndMissingProxy, TestSize.Level1)
{
    g_connection.reset();
    g_ddk = nullptr;
    Hdi::selected = nullptr;
    EXPECT_EQ(OH_BlockStorage_Init(), OH_BLOCKSTORAGE_DDK_SERVICE_ERROR);
    Hdi::selected = mock_;
    OHOS::HDI::testRemote = nullptr;
    EXPECT_EQ(OH_BlockStorage_Init(), OH_BLOCKSTORAGE_DDK_SERVICE_ERROR);
    OHOS::HDI::testRemote = new OHOS::HDI::BlockStorageRemote();
    EXPECT_CALL(*mock_, Init()).WillOnce(Return(201));
    EXPECT_EQ(OH_BlockStorage_Init(), 201);
    EXPECT_CALL(*mock_, Init()).WillOnce(Return(0));
    EXPECT_EQ(OH_BlockStorage_Init(), 0);
    ASSERT_NE(g_connection, nullptr);
    EXPECT_NE(g_connection->registration.recipient, nullptr);
    auto listener = g_connection->registration.recipient;
    listener->OnRemoteDied(OHOS::wptr<OHOS::IRemoteObject>(OHOS::HDI::testRemote));
    EXPECT_EQ(CheckConnection(g_connection), OH_BLOCKSTORAGE_DDK_SERVICE_ERROR);
    EXPECT_EQ(OH_BlockStorage_Release(), OH_BLOCKSTORAGE_DDK_SERVICE_ERROR);
}
HWTEST_F(BlockStorageDdkTest, OpenForwardsAddressAndOwnsFd, TestSize.Level1)
{
    const int fd = BlockStorageTest::NewFd();
    EXPECT_CALL(*mock_, Open((uint64_t{2} << 32) | 3, _)).WillOnce(DoAll(SetArgReferee<1>(fd), Return(0)));
    BlockStorage_Device* opened = nullptr;
    EXPECT_EQ(OH_BlockStorage_Open((uint64_t{2} << 48) | (uint64_t{3} << 32), &opened), 0);
    ASSERT_NE(opened, nullptr);
    EXPECT_EQ(opened->blockSize, 0u);
    EXPECT_CALL(*mock_, Close(opened->deviceId)).WillOnce(Return(0));
    EXPECT_EQ(OH_BlockStorage_Close(&opened), 0);
    EXPECT_EQ(opened, nullptr);
    EXPECT_EQ(BlockStorageTest::env.files.count(fd), 0u);
    EXPECT_EQ(OH_BlockStorage_Open(0, nullptr), OH_BLOCKSTORAGE_DDK_DEVICE_NOT_FOUND);
}
HWTEST_F(BlockStorageDdkTest, OpenFailureAndCompensation, TestSize.Level1)
{
    for (int code : std::initializer_list<int>{OH_BLOCKSTORAGE_DDK_IO_ERROR, -3, 0})
    {
        BlockStorage_Device* opened = nullptr;
        EXPECT_CALL(*mock_, Open(_, _)).WillOnce(Return(code));
        if (code <= 0)
            EXPECT_CALL(*mock_, Close(0)).WillOnce(Return(0));
        EXPECT_EQ(OH_BlockStorage_Open(0, &opened), code > 0 ? code : OH_BLOCKSTORAGE_DDK_SERVICE_ERROR);
        EXPECT_EQ(opened, nullptr);
    }
    const int fd = BlockStorageTest::NewFd();
    EXPECT_CALL(*mock_, Open(_, _)).WillOnce(DoAll(SetArgReferee<1>(fd), Return(-3)));
    EXPECT_CALL(*mock_, Close(0)).WillOnce(Return(OH_BLOCKSTORAGE_DDK_IO_ERROR));
    BlockStorage_Device* opened = nullptr;
    EXPECT_EQ(OH_BlockStorage_Open(0, &opened), OH_BLOCKSTORAGE_DDK_SERVICE_ERROR);
    EXPECT_EQ(BlockStorageTest::env.files.count(fd), 0u);
}
HWTEST_F(BlockStorageDdkTest, CloseRetainsOrConsumesHandle, TestSize.Level1)
{
    EXPECT_EQ(OH_BlockStorage_Close(nullptr), OH_BLOCKSTORAGE_DDK_DEVICE_NOT_FOUND);
    BlockStorage_Device* empty = nullptr;
    EXPECT_EQ(OH_BlockStorage_Close(&empty), OH_BLOCKSTORAGE_DDK_DEVICE_NOT_FOUND);
    for (int code : std::initializer_list<int>{OH_BLOCKSTORAGE_DDK_IO_ERROR, -3, 201})
    {
        EXPECT_CALL(*mock_, Close(17)).WillOnce(Return(code));
        auto original = dev_;
        EXPECT_EQ(OH_BlockStorage_Close(&dev_), code < 0 ? OH_BLOCKSTORAGE_DDK_SERVICE_ERROR : code);
        EXPECT_EQ(dev_, original);
    }
    EXPECT_CALL(*mock_, Close(17)).WillOnce(Return(OH_BLOCKSTORAGE_DDK_DEVICE_NOT_FOUND));
    BlockStorageTest::env.failClose = true;
    EXPECT_EQ(OH_BlockStorage_Close(&dev_), OH_BLOCKSTORAGE_DDK_IO_ERROR);
    EXPECT_EQ(dev_, nullptr);
}
HWTEST_F(BlockStorageDdkTest, DeadAndObsoleteConnections, TestSize.Level1)
{
    auto original = g_connection;
    g_connection = std::make_shared<BlockStorageConnection>();
    EXPECT_EQ(OH_BlockStorage_Sync(dev_, &response_), OH_BLOCKSTORAGE_DDK_SERVICE_ERROR);
    EXPECT_EQ(OH_BlockStorage_Close(&dev_), OH_BLOCKSTORAGE_DDK_SERVICE_ERROR);
    original->remoteDied = true;
    EXPECT_EQ(OH_BlockStorage_Close(&dev_), 0);
    EXPECT_EQ(dev_, nullptr);
    g_ddk = nullptr;
    EXPECT_EQ(OH_BlockStorage_Sync(nullptr, &response_), 401);
    EXPECT_EQ(OH_BlockStorage_GetDeviceInfo(nullptr, nullptr), OH_BLOCKSTORAGE_DDK_INIT_ERROR);
}
HWTEST_F(BlockStorageDdkTest, InfoAndSafeStrings, TestSize.Level1)
{
    Hdi::BlockStorageDeviceInfo info{};
    info.vendorId = "123456789012";
    info.deviceType = 0xFF;
    info.blockSize = 4096;
    EXPECT_CALL(*mock_, GetDeviceInfo(17, _)).WillOnce(DoAll(SetArgReferee<1>(info), Return(0)));
    BlockStorageDeviceInfo out{};
    EXPECT_EQ(OH_BlockStorage_GetDeviceInfo(dev_, &out), 0);
    EXPECT_STREQ(out.vendorId, "12345678");
    EXPECT_EQ(out.deviceType, 0xFF);
    EXPECT_EQ(out.blockSize, 4096u);
    EXPECT_EQ(OH_BlockStorage_GetDeviceInfo(nullptr, &out), OH_BLOCKSTORAGE_DDK_DEVICE_NOT_FOUND);
    EXPECT_CALL(*mock_, GetDeviceInfo(17, _)).WillOnce(Return(-3));
    EXPECT_EQ(OH_BlockStorage_GetDeviceInfo(dev_, &out), OH_BLOCKSTORAGE_DDK_SERVICE_ERROR);
    char buffer[4]{};
    EXPECT_FALSE(CopyStringToArray("abc", nullptr, 4));
    EXPECT_FALSE(CopyStringToArray("abc", buffer, 0));
    BlockStorageTest::env.failCopy = true;
    EXPECT_FALSE(CopyStringToArray("abc", buffer, 4));
}
HWTEST_F(BlockStorageDdkTest, CapacityValidityAndCache, TestSize.Level1)
{
    uint64_t count = 77;
    uint32_t size = 88;
    struct Sample
    {
        uint8_t status;
        uint32_t actual;
        int residue;
        uint64_t count;
        uint32_t size;
        bool valid;
    };
    for (auto sample :
         {Sample{0, 8, 0, 1000, 4096, true}, Sample{0, 12, 20, 9007199254740993ULL, 512, true},
          Sample{2, 8, 0, 1000, 4096, false}, Sample{0, 4, 4, 1000, 4096, false}, Sample{0, 8, -1, 1000, 4096, false},
          Sample{0, 8, 0, 0, 4096, false}, Sample{0, 8, 0, 1000, 0, false}, Sample{0, 16, 0, 1000, 4096, false}})
    {
        const uint32_t previous = dev_->blockSize;
        EXPECT_CALL(*mock_, ReadCapacity(17, _, _, _))
            .WillOnce(Invoke(
                [sample](uint64_t, uint64_t& n, uint32_t& b, Hdi::BlockStorageResponse& r)
                {
                    n = sample.count;
                    b = sample.size;
                    r = {};
                    r.status = sample.status;
                    r.transferredLength = sample.actual;
                    r.resId = sample.residue;
                    return 0;
                }));
        count = 77;
        size = 88;
        EXPECT_EQ(OH_BlockStorage_ReadCapacity(dev_, &count, &size, &response_), 0);
        EXPECT_EQ(dev_->blockSize, sample.valid ? sample.size : previous);
        EXPECT_EQ(count, sample.valid ? sample.count : 77u);
    }
    EXPECT_EQ(OH_BlockStorage_ReadCapacity(dev_, nullptr, &size, &response_), 401);
    EXPECT_EQ(OH_BlockStorage_ReadCapacity(dev_, &count, nullptr, &response_), 401);
}
HWTEST_F(BlockStorageDdkTest, CommandErrorsAndDeviceResults, TestSize.Level1)
{
    for (int code : std::initializer_list<int>{OH_BLOCKSTORAGE_DDK_IO_ERROR, OH_BLOCKSTORAGE_DDK_TIMEOUT, -3, 1900001})
    {
        EXPECT_CALL(*mock_, Sync(17, _)).WillOnce(Return(code));
        if (code == OH_BLOCKSTORAGE_DDK_IO_ERROR || code == OH_BLOCKSTORAGE_DDK_TIMEOUT)
            ErrorDetail(code);
        EXPECT_EQ(OH_BlockStorage_Sync(dev_, &response_), code == 1900001 ? OH_BLOCKSTORAGE_DDK_INIT_ERROR
                                                          : code < 0      ? OH_BLOCKSTORAGE_DDK_SERVICE_ERROR
                                                                          : code);
    }
    for (uint8_t status : {uint8_t{0}, uint8_t{2}, uint8_t{8}})
    {
        EXPECT_CALL(*mock_, Sync(17, _))
            .WillOnce(Invoke(
                [status](uint64_t, Hdi::BlockStorageResponse& r)
                {
                    r = {};
                    r.status = status;
                    r.sbLenWr = 3;
                    r.senseData = {0x70, 0, 5};
                    r.maskedStatus = 1;
                    r.hostStatus = 0x10;
                    r.driverStatus = 8;
                    r.resId = 7;
                    r.duration = 20;
                    return 0;
                }));
        EXPECT_EQ(OH_BlockStorage_Sync(dev_, &response_), 0);
        EXPECT_EQ(response_.status, status);
        EXPECT_EQ(response_.senseData[2], 5);
        EXPECT_EQ(response_.duration, 20u);
        EXPECT_EQ(response_.maskedStatus, 1);
        EXPECT_EQ(response_.hostStatus, 0x10);
        EXPECT_EQ(response_.driverStatus, 8);
        EXPECT_EQ(response_.resId, 7);
    }
    EXPECT_EQ(OH_BlockStorage_Sync(nullptr, &response_), 401);
    EXPECT_EQ(OH_BlockStorage_Sync(dev_, nullptr), 401);
}
HWTEST_F(BlockStorageDdkTest, InvalidSenseNeverPublishes, TestSize.Level1)
{
    for (int length : {3, 253})
    {
        EXPECT_CALL(*mock_, Sync(17, _))
            .WillOnce(Invoke(
                [length](uint64_t, Hdi::BlockStorageResponse& r)
                {
                    r = {};
                    r.sbLenWr = static_cast<uint8_t>(length);
                    return 0;
                }));
        response_.status = 77;
        EXPECT_EQ(OH_BlockStorage_Sync(dev_, &response_), OH_BLOCKSTORAGE_DDK_MEMORY_ERROR);
        EXPECT_EQ(response_.status, 77);
    }
    EXPECT_CALL(*mock_, Sync(17, _))
        .WillOnce(Invoke(
            [](uint64_t, Hdi::BlockStorageResponse& r)
            {
                r = {};
                r.sbLenWr = 1;
                r.senseData = {1};
                return 0;
            }));
    BlockStorageTest::env.failCopy = true;
    EXPECT_EQ(OH_BlockStorage_Sync(dev_, &response_), OH_BLOCKSTORAGE_DDK_MEMORY_ERROR);
}
HWTEST_F(BlockStorageDdkTest, ErrorDetailsAreCachedOnlyForServiceErrors, TestSize.Level1)
{
    EXPECT_CALL(*mock_, Sync(17, _)).WillOnce(Return(OH_BLOCKSTORAGE_DDK_IO_ERROR));
    ErrorDetail();
    EXPECT_EQ(OH_BlockStorage_Sync(dev_, &response_), OH_BLOCKSTORAGE_DDK_IO_ERROR);
    BlockStorageErrorDetail detail{};
    EXPECT_EQ(OH_BlockStorage_GetLastError(dev_, &detail), 0);
    EXPECT_EQ(detail.senseKey, 5);
    EXPECT_EQ(OH_BlockStorage_GetLastError(nullptr, &detail), 0);
    EXPECT_EQ(detail.errorCode, 0);
    EXPECT_EQ(OH_BlockStorage_GetLastError(dev_, nullptr), 0);
    EXPECT_CALL(*mock_, Sync(17, _)).WillOnce(Return(OH_BLOCKSTORAGE_DDK_IO_ERROR));
    EXPECT_CALL(*mock_, GetLastError(17, _)).WillOnce(Return(-3));
    EXPECT_EQ(OH_BlockStorage_Sync(dev_, &response_), OH_BLOCKSTORAGE_DDK_IO_ERROR);
}
HWTEST_F(BlockStorageDdkTest, ReadWriteMappingValidation, TestSize.Level1)
{
    EXPECT_EQ(OH_BlockStorage_Read(dev_, 0, 1, nullptr, &response_), 401);
    for (int which = 0; which < 8; ++which)
    {
        BlockStorage_DeviceMemMap map{which == 0   ? nullptr
                                      : which == 1 ? static_cast<uint8_t*>(MAP_FAILED)
                                                   : data_.data(),
                                      which == 2 ? size_t{0} : data_.size(), 512, 512, 0};
        uint32_t count = 1;
        dev_->blockSize = 512;
        if (which == 3)
            map.offset = UINT32_MAX;
        if (which == 4)
            map.bufferLength = 0;
        if (which == 5)
            count = 0;
        if (which == 6)
            dev_->blockSize = 0;
        if (which == 7)
            map.bufferLength = 511;
        EXPECT_EQ(OH_BlockStorage_Read(dev_, 0, count, &map, &response_), 401);
    }
    dev_->blockSize = UINT32_MAX;
    EXPECT_EQ(OH_BlockStorage_Write(dev_, 0, 2, map_, &response_), 401);
}
HWTEST_F(BlockStorageDdkTest, MappedReadAndWriteForwardExactRange, TestSize.Level1)
{
    EXPECT_CALL(*mock_, Read(17, _, _))
        .WillOnce(Invoke(
            [](uint64_t, const Hdi::BlockStorageIORequest& q, Hdi::BlockStorageResponse& r)
            {
                EXPECT_EQ(q.lba, UINT64_MAX);
                EXPECT_EQ(q.count, 1u);
                EXPECT_EQ(q.memMapSize, 2048u);
                EXPECT_EQ(q.offset, 512u);
                EXPECT_EQ(q.bufferLength, 512u);
                r = {};
                r.status = 2;
                r.transferredLength = 128;
                return 0;
            }));
    EXPECT_EQ(OH_BlockStorage_Read(dev_, UINT64_MAX, 1, map_, &response_), 0);
    EXPECT_EQ(map_->transferredLength, 128u);
    EXPECT_EQ(response_.status, 2);
    EXPECT_CALL(*mock_, Write(17, _, _))
        .WillOnce(Invoke(
            [](uint64_t, const Hdi::BlockStorageIORequest&, Hdi::BlockStorageResponse& r)
            {
                r = {};
                r.transferredLength = 512;
                return 0;
            }));
    EXPECT_EQ(OH_BlockStorage_Write(dev_, 0, 1, map_, &response_), 0);
    EXPECT_EQ(map_->transferredLength, 512u);
    EXPECT_CALL(*mock_, Read(17, _, _))
        .WillOnce(Invoke(
            [](uint64_t, const Hdi::BlockStorageIORequest&, Hdi::BlockStorageResponse& r)
            {
                r = {};
                r.transferredLength = 513;
                return 0;
            }));
    EXPECT_EQ(OH_BlockStorage_Read(dev_, 0, 1, map_, &response_), OH_BLOCKSTORAGE_DDK_MEMORY_ERROR);
    EXPECT_CALL(*mock_, Read(17, _, _)).WillOnce(Return(-3));
    EXPECT_EQ(OH_BlockStorage_Read(dev_, 0, 1, map_, &response_), OH_BLOCKSTORAGE_DDK_SERVICE_ERROR);
}
struct CryptoContext
{
    int mode = 0, calls = 0;
    uint32_t length = 0;
};
int32_t Transform(const uint8_t* in, uint32_t length, uint8_t* out, uint32_t capacity, uint32_t* actual, uint64_t,
                  void* opaque)
{
    auto& c = *static_cast<CryptoContext*>(opaque);
    ++c.calls;
    c.length = length;
    EXPECT_NE(in, out);
    EXPECT_GE(capacity, length);
    for (uint32_t i = 0; i < length; ++i)
        out[i] = in[i] ^ 0xFF;
    *actual = c.mode == 1 ? length - 1 : c.mode == 2 ? length + 1 : length;
    return c.mode == 3 ? 1 : 0;
}
HWTEST_F(BlockStorageDdkTest, CryptoWriteSuccessFailureAndCiphertextRetention, TestSize.Level1)
{
    CryptoContext ctx;
    BlockStorage_CryptoVendorCallback callback{Transform, Transform, &ctx};
    EXPECT_EQ(OH_BlockStorage_SetCryptoVendorCallback(dev_, &callback), 0);
    for (int mode : {1, 2, 3})
    {
        ctx.mode = mode;
        data_.fill(0x11);
        EXPECT_EQ(OH_BlockStorage_Write(dev_, 0, 1, map_, &response_), OH_BLOCKSTORAGE_DDK_CRYPTO_ERROR);
        EXPECT_EQ(data_[512], 0x11);
    }
    ctx.mode = 0;
    data_.fill(0x11);
    EXPECT_CALL(*mock_, Write(17, _, _)).WillOnce(Return(-3));
    EXPECT_EQ(OH_BlockStorage_Write(dev_, 0, 1, map_, &response_), OH_BLOCKSTORAGE_DDK_SERVICE_ERROR);
    EXPECT_EQ(data_[512], 0xEE);
    BlockStorageTest::env.failCopy = true;
    EXPECT_EQ(OH_BlockStorage_Write(dev_, 0, 1, map_, &response_), OH_BLOCKSTORAGE_DDK_MEMORY_ERROR);
}
HWTEST_F(BlockStorageDdkTest, CryptoReadActualLengthAndFailureOutputs, TestSize.Level1)
{
    CryptoContext ctx;
    BlockStorage_CryptoVendorCallback callback{nullptr, Transform, &ctx};
    EXPECT_EQ(OH_BlockStorage_SetCryptoVendorCallback(dev_, &callback), 0);
    for (int mode : {0, 1, 2, 3, 4})
    {
        ctx.mode = mode;
        data_.fill(0xAA);
        map_->transferredLength = 99;
        response_.status = 77;
        EXPECT_CALL(*mock_, Read(17, _, _))
            .WillOnce(Invoke(
                [](uint64_t, const Hdi::BlockStorageIORequest&, Hdi::BlockStorageResponse& r)
                {
                    r = {};
                    r.transferredLength = 128;
                    return 0;
                }));
        BlockStorageTest::env.failCopy = mode == 4;
        EXPECT_EQ(OH_BlockStorage_Read(dev_, 0, 1, map_, &response_), mode == 0   ? 0
                                                                      : mode == 4 ? OH_BLOCKSTORAGE_DDK_MEMORY_ERROR
                                                                                  : OH_BLOCKSTORAGE_DDK_CRYPTO_ERROR);
        EXPECT_EQ(ctx.length, 128u);
        EXPECT_EQ(data_[512], mode == 0 ? 0x55 : 0xAA);
        if (mode)
            EXPECT_EQ(map_->transferredLength, 99u);
    }
    BlockStorageTest::env.failCopy = false;
    int calls = ctx.calls;
    EXPECT_CALL(*mock_, Read(17, _, _))
        .WillOnce(Invoke(
            [](uint64_t, const Hdi::BlockStorageIORequest&, Hdi::BlockStorageResponse& r)
            {
                r = {};
                return 0;
            }));
    EXPECT_EQ(OH_BlockStorage_Read(dev_, 0, 1, map_, &response_), 0);
    EXPECT_EQ(ctx.calls, calls);
    EXPECT_EQ(OH_BlockStorage_SetCryptoVendorCallback(dev_, nullptr), 0);
    EXPECT_FALSE(dev_->cryptoCbSet);
    EXPECT_EQ(OH_BlockStorage_SetCryptoVendorCallback(nullptr, nullptr), OH_BLOCKSTORAGE_DDK_DEVICE_NOT_FOUND);
    BlockStorageTest::Close(dev_->memMapFd);
    dev_->memMapFd = -1;
    EXPECT_EQ(OH_BlockStorage_SetCryptoVendorCallback(dev_, nullptr), OH_BLOCKSTORAGE_DDK_INIT_ERROR);
}
HWTEST_F(BlockStorageDdkTest, CreateAndDestroyMappingFailures, TestSize.Level1)
{
    BlockStorage_DeviceMemMap* mapping = nullptr;
    EXPECT_EQ(OH_BlockStorage_CreateDeviceMemMap(nullptr, 512, &mapping), OH_BLOCKSTORAGE_DDK_DEVICE_NOT_FOUND);
    EXPECT_EQ(OH_BlockStorage_CreateDeviceMemMap(dev_, 512, nullptr), OH_BLOCKSTORAGE_DDK_DEVICE_NOT_FOUND);
    for (size_t n : {size_t{0}, static_cast<size_t>(UINT32_MAX) + 1})
        EXPECT_EQ(OH_BlockStorage_CreateDeviceMemMap(dev_, n, &mapping), 401);
    BlockStorageTest::env.failTruncate = true;
    EXPECT_EQ(OH_BlockStorage_CreateDeviceMemMap(dev_, 512, &mapping), OH_BLOCKSTORAGE_DDK_MEMORY_ERROR);
    BlockStorageTest::env.failTruncate = false;
    BlockStorageTest::env.failMap = true;
    EXPECT_EQ(OH_BlockStorage_CreateDeviceMemMap(dev_, 512, &mapping), OH_BLOCKSTORAGE_DDK_MEMORY_ERROR);
    BlockStorageTest::env.failMap = false;
    EXPECT_EQ(OH_BlockStorage_CreateDeviceMemMap(dev_, 1024, &mapping), 0);
    ASSERT_NE(mapping, nullptr);
    EXPECT_EQ(mapping->bufferLength, 1024u);
    BlockStorageTest::env.failUnmap = true;
    EXPECT_EQ(OH_BlockStorage_DestroyDeviceMemMap(mapping), OH_BLOCKSTORAGE_DDK_MEMORY_ERROR);
    BlockStorageTest::env.failUnmap = false;
    EXPECT_EQ(OH_BlockStorage_DestroyDeviceMemMap(mapping), 0);
    EXPECT_TRUE(BlockStorageTest::env.maps.empty());
    EXPECT_EQ(OH_BlockStorage_DestroyDeviceMemMap(nullptr), OH_BLOCKSTORAGE_DDK_DEVICE_NOT_FOUND);
    BlockStorageTest::Close(dev_->memMapFd);
    dev_->memMapFd = -1;
    EXPECT_EQ(OH_BlockStorage_CreateDeviceMemMap(dev_, 512, &mapping), OH_BLOCKSTORAGE_DDK_DEVICE_NOT_FOUND);
}
HWTEST_F(BlockStorageDdkTest, SecurityAndControlCommands, TestSize.Level1)
{
    EXPECT_CALL(*mock_, SendSecurityCommand(17, false, 0xEF, 0x1234, true, 2048, 512, 512, _))
        .WillOnce(Invoke(
            [](uint64_t, bool, uint8_t, uint16_t, bool, uint32_t, uint32_t, uint32_t, Hdi::BlockStorageResponse& r)
            {
                r = {};
                r.status = 8;
                r.transferredLength = 128;
                return 0;
            }));
    EXPECT_EQ(OH_BlockStorage_SendSecurityCommand(dev_, false, 0xEF, 0x1234, true, map_, &response_), 0);
    EXPECT_EQ(map_->transferredLength, 128u);
    EXPECT_EQ(response_.status, 8);
    map_->bufferLength = 513;
    EXPECT_EQ(OH_BlockStorage_SendSecurityCommand(dev_, true, 0, 0, true, map_, &response_), 401);
    map_->bufferLength = 512;
    EXPECT_EQ(OH_BlockStorage_SendSecurityCommand(dev_, true, 0, 0, false, nullptr, &response_), 401);
    EXPECT_CALL(*mock_, SendSecurityCommand(17, true, 0, 0, false, 2048, 512, 512, _))
        .WillOnce(Invoke(
            [](uint64_t, bool, uint8_t, uint16_t, bool, uint32_t, uint32_t, uint32_t, Hdi::BlockStorageResponse& r)
            {
                r = {};
                r.transferredLength = 513;
                return 0;
            }));
    EXPECT_EQ(OH_BlockStorage_SendSecurityCommand(dev_, true, 0, 0, false, map_, &response_),
              OH_BLOCKSTORAGE_DDK_MEMORY_ERROR);
    EXPECT_CALL(*mock_, SendSecurityCommand(_, _, _, _, _, _, _, _, _)).WillOnce(Return(-3));
    EXPECT_EQ(OH_BlockStorage_SendSecurityCommand(dev_, true, 0, 0, false, map_, &response_),
              OH_BLOCKSTORAGE_DDK_SERVICE_ERROR);
    EXPECT_EQ(OH_BlockStorage_Discard(dev_, 0, 0, &response_), 401);
    EXPECT_CALL(*mock_, Discard(17, UINT64_MAX, 1, _)).WillOnce(Return(0));
    EXPECT_EQ(OH_BlockStorage_Discard(dev_, UINT64_MAX, 1, &response_), 0);
    EXPECT_CALL(*mock_, Eject(17, _)).WillOnce(Return(0));
    EXPECT_EQ(OH_BlockStorage_Eject(dev_, &response_), 0);
    BlockStorage_StartStopRequest request{0x81, 0xF3, 0xFF, 7000};
    EXPECT_CALL(*mock_, StartStopUnit(17, _, _))
        .WillOnce(Invoke(
            [](uint64_t, const Hdi::BlockStorageStartStopRequest& q, Hdi::BlockStorageResponse&)
            {
                EXPECT_EQ(q.byte1, 0x81);
                EXPECT_EQ(q.byte4, 0xF3);
                EXPECT_EQ(q.control, 0xFF);
                EXPECT_EQ(q.timeout, 7000u);
                return 0;
            }));
    EXPECT_EQ(OH_BlockStorage_StartStopUnit(dev_, &request, &response_), 0);
    EXPECT_EQ(OH_BlockStorage_StartStopUnit(dev_, nullptr, &response_), 401);
}

HWTEST_F(BlockStorageDdkTest, NullArgumentsAndUnavailableConnections, TestSize.Level1)
{
    uint64_t count = 0;
    uint32_t size = 0;
    BlockStorage_StartStopRequest request{};
    BlockStorageDeviceInfo info{};
    EXPECT_EQ(OH_BlockStorage_ReadCapacity(nullptr, &count, &size, &response_), 401);
    EXPECT_EQ(OH_BlockStorage_Read(nullptr, 0, 1, map_, &response_), 401);
    EXPECT_EQ(OH_BlockStorage_Discard(nullptr, 0, 1, &response_), 401);
    EXPECT_EQ(OH_BlockStorage_SendSecurityCommand(nullptr, true, 0, 0, false, map_, &response_), 401);
    EXPECT_EQ(OH_BlockStorage_Eject(nullptr, &response_), 401);
    EXPECT_EQ(OH_BlockStorage_StartStopUnit(nullptr, &request, &response_), 401);
    EXPECT_EQ(OH_BlockStorage_GetDeviceInfo(dev_, nullptr), OH_BLOCKSTORAGE_DDK_DEVICE_NOT_FOUND);
    g_ddk = nullptr;
    EXPECT_EQ(OH_BlockStorage_Open(0, &dev_), OH_BLOCKSTORAGE_DDK_INIT_ERROR);
    EXPECT_EQ(OH_BlockStorage_Sync(dev_, &response_), OH_BLOCKSTORAGE_DDK_INIT_ERROR);
    g_ddk = mock_;
    g_connection = std::make_shared<BlockStorageConnection>();
    EXPECT_EQ(OH_BlockStorage_GetDeviceInfo(dev_, &info), OH_BLOCKSTORAGE_DDK_SERVICE_ERROR);
    dev_->connection.reset();
    EXPECT_EQ(OH_BlockStorage_Close(&dev_), OH_BLOCKSTORAGE_DDK_INIT_ERROR);
}
HWTEST_F(BlockStorageDdkTest, RemainingResponseAndRangeBounds, TestSize.Level1)
{
    map_->offset = 2040;
    EXPECT_EQ(OH_BlockStorage_Read(dev_, 0, 1, map_, &response_), 401);
    map_->offset = 512;
    EXPECT_CALL(*mock_, Sync(17, _))
        .WillOnce(Invoke(
            [](uint64_t, Hdi::BlockStorageResponse& r)
            {
                r = {};
                r.sbLenWr = 253;
                r.senseData.resize(253);
                return 0;
            }));
    EXPECT_EQ(OH_BlockStorage_Sync(dev_, &response_), OH_BLOCKSTORAGE_DDK_MEMORY_ERROR);
    uint64_t count = 77;
    uint32_t size = 88;
    EXPECT_CALL(*mock_, ReadCapacity(17, _, _, _)).WillOnce(Return(-3));
    EXPECT_EQ(OH_BlockStorage_ReadCapacity(dev_, &count, &size, &response_), OH_BLOCKSTORAGE_DDK_SERVICE_ERROR);
    EXPECT_CALL(*mock_, ReadCapacity(17, _, _, _))
        .WillOnce(Invoke(
            [](uint64_t, uint64_t& c, uint32_t& b, Hdi::BlockStorageResponse& r)
            {
                c = 10;
                b = 512;
                r = {};
                r.transferredLength = 8;
                r.resId = 24;
                return 0;
            }));
    EXPECT_EQ(OH_BlockStorage_ReadCapacity(dev_, &count, &size, &response_), 0);
    EXPECT_EQ(count, 77u);
    BlockStorage_CryptoVendorCallback callback{};
    EXPECT_EQ(OH_BlockStorage_SetCryptoVendorCallback(dev_, &callback), 0);
    EXPECT_CALL(*mock_, Write(17, _, _)).WillOnce(Return(0));
    EXPECT_EQ(OH_BlockStorage_Write(dev_, 0, 1, map_, &response_), 0);
    EXPECT_CALL(*mock_, Read(17, _, _))
        .WillOnce(Invoke(
            [](uint64_t, const Hdi::BlockStorageIORequest&, Hdi::BlockStorageResponse& r)
            {
                r = {};
                r.transferredLength = 1;
                return 0;
            }));
    EXPECT_EQ(OH_BlockStorage_Read(dev_, 0, 1, map_, &response_), 0);
    BlockStorageTest::Close(dev_->memMapFd);
    dev_->memMapFd = -1;
    EXPECT_CALL(*mock_, Close(17)).WillOnce(Return(0));
    EXPECT_EQ(OH_BlockStorage_Close(&dev_), 0);
    auto* empty = new BlockStorage_DeviceMemMap{nullptr, 10, 0, 10, 0};
    EXPECT_EQ(OH_BlockStorage_DestroyDeviceMemMap(empty), 0);
    EXPECT_TRUE(IsIpcFailure(OH_BLOCKSTORAGE_DDK_AUTH_FAILED + 1));
}
HWTEST_F(BlockStorageDdkTest, StaleAndExpiredDeathCallbacksIgnored, TestSize.Level1)
{
    auto connection = std::make_shared<BlockStorageConnection>();
    auto listener = OHOS::sptr<BlockStorageDeathRecipient>(new BlockStorageDeathRecipient(connection));
    OHOS::sptr<OHOS::IRemoteObject> remote = new OHOS::HDI::BlockStorageRemote();
    listener->OnRemoteDied(OHOS::wptr<OHOS::IRemoteObject>(remote));
    EXPECT_FALSE(connection->remoteDied);
    connection->registration.recipient = listener;
    connection->registration.remote = OHOS::HDI::testRemote;
    listener->OnRemoteDied(OHOS::wptr<OHOS::IRemoteObject>(remote));
    EXPECT_FALSE(connection->remoteDied);
    OHOS::sptr<OHOS::IRemoteObject> absent;
    listener->OnRemoteDied(OHOS::wptr<OHOS::IRemoteObject>(absent));
    EXPECT_TRUE(connection->remoteDied);
    connection->registration = {};
    connection.reset();
    listener->OnRemoteDied(OHOS::wptr<OHOS::IRemoteObject>(absent));
    DeathRecipientRegistration registration;
    registration.remote = remote;
    RemoveDeathRecipient(registration);
}

HWTEST_F(BlockStorageDdkTest, InitDeathRegistrationFailure, TestSize.Level1)
{
    g_connection.reset();
    g_ddk = nullptr;
    auto remote = OHOS::sptr<OHOS::HDI::BlockStorageRemote>(new OHOS::HDI::BlockStorageRemote());
    remote->acceptRecipient = false;
    OHOS::HDI::testRemote = remote;
    EXPECT_CALL(*mock_, Init()).WillOnce(Return(0));
    EXPECT_EQ(OH_BlockStorage_Init(), OH_BLOCKSTORAGE_DDK_SERVICE_ERROR);
    EXPECT_EQ(g_connection, nullptr);
}
HWTEST_F(BlockStorageDdkTest, ExtensionUsbFieldIsDecodedOnlyByCapi, TestSize.Level1)
{
    for (uint32_t usbId : {0x00020003u, 0x80010007u, 0xFFFF00FFu}) {
        const uint64_t frameworkId = static_cast<uint64_t>(usbId) << 32;
        const uint64_t expected = (static_cast<uint64_t>(usbId >> 16) << 32) | (usbId & 0xFFFF);
        const int fd = BlockStorageTest::NewFd();
        EXPECT_CALL(*mock_, Open(expected, _)).WillOnce(DoAll(SetArgReferee<1>(fd), Return(0)));
        BlockStorage_Device *opened = nullptr;
        ASSERT_EQ(OH_BlockStorage_Open(frameworkId, &opened), 0);
        ASSERT_NE(opened, nullptr);
        EXPECT_EQ(opened->deviceId, expected);
        EXPECT_CALL(*mock_, Close(expected)).WillOnce(Return(0));
        EXPECT_EQ(OH_BlockStorage_Close(&opened), 0);
        EXPECT_EQ(opened, nullptr);
    }
}
}  // namespace
