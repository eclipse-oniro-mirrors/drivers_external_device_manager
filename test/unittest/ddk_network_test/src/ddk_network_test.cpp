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

#include "network_client_test_support.h"
#include <gtest/gtest.h>
#include <future>
using namespace testing;
using namespace testing::ext;
// 逐次定位显式 nothrow 分配，以验证客户端内存不足的返回值。
thread_local int failAllocation = -1;
void *operator new(std::size_t n, const std::nothrow_t &) noexcept {
    if (failAllocation == 0) {
        failAllocation = -1;
        return nullptr;
    }
    if (failAllocation > 0)
        --failAllocation;
    try {
        return ::operator new(n);
    } catch (...) {
        return nullptr;
    }
}
// 编译完整客户端源文件，使连接身份和回调生命周期获得真实分支统计。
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
#include "network_ddk_api.cpp"
#undef pthread_create
#undef INetworkPeripheralDdk
#undef hdi_objcast
class NetworkDdkTest : public Test {
  public:
    sptr<NiceMock<MockNetworkDdk>> mock;
    Network_Device dev;
    void SetUp() override {
        mock = new NiceMock<MockNetworkDdk>();
        g_ddk = mock;
        g_connection = std::make_shared<NetworkConnection>();
        dev.connection = g_connection;
        dev.maxFrameSize = 1514;
    }
    void TearDown() override {
        g_ddk = nullptr;
        g_connection.reset();
    }
};
static void Error(void*, int32_t)
{
}

static void Link(void *ctx, Network_LinkEventType, const Network_LinkStateInfo *) {
    ++*static_cast<int *>(ctx);
}
static void Rx(void *ctx, const uint8_t *, uint32_t) {
    ++*static_cast<int *>(ctx);
}
// 覆盖空句柄、连接失效和正常代理调用的公共分发路径。
HWTEST_F(NetworkDdkTest, DispatchAndConnection, TestSize.Level1) {
    Network_Protocol proto{};
    NetworkDeviceInfo info{};
    uint32_t value{};
    uint8_t mac[6]{};
    uint8_t data[1600]{};
    Network_LinkStateInfo link{};
    NetworkStats stats{};
    NetworkErrorDetail error{};
    dev.impl.deviceId = 0x1234;
    EXPECT_CALL(*mock.GetRefPtr(), Start(Field(&Hdi::NetworkDdkDevice::deviceId, 0x1234))).Times(1);
    EXPECT_CALL(*mock.GetRefPtr(), Stop(Field(&Hdi::NetworkDdkDevice::deviceId, 0x1234))).Times(1);
    EXPECT_CALL(*mock.GetRefPtr(), GetProtocol(Field(&Hdi::NetworkDdkDevice::deviceId, 0x1234), _)).Times(1);
    EXPECT_CALL(*mock.GetRefPtr(), GetDeviceInfo(Field(&Hdi::NetworkDdkDevice::deviceId, 0x1234), _)).Times(1);
    EXPECT_CALL(*mock.GetRefPtr(), GetCapabilities(Field(&Hdi::NetworkDdkDevice::deviceId, 0x1234), _)).Times(1);
    EXPECT_CALL(*mock.GetRefPtr(), GetMacAddr(Field(&Hdi::NetworkDdkDevice::deviceId, 0x1234), _)).Times(1);
    EXPECT_CALL(*mock.GetRefPtr(),
                SetMacAddr(Field(&Hdi::NetworkDdkDevice::deviceId, 0x1234), ElementsAre(0, 0, 0, 0, 0, 0)))
        .Times(1);
    EXPECT_CALL(*mock.GetRefPtr(), GetMtu(Field(&Hdi::NetworkDdkDevice::deviceId, 0x1234), _)).Times(1);
    EXPECT_CALL(*mock.GetRefPtr(), GetLinkState(Field(&Hdi::NetworkDdkDevice::deviceId, 0x1234), _)).Times(1);
    EXPECT_CALL(*mock.GetRefPtr(), SetPacketFilter(Field(&Hdi::NetworkDdkDevice::deviceId, 0x1234), 1)).Times(1);
    EXPECT_CALL(*mock.GetRefPtr(), SetMulticastFilter(Field(&Hdi::NetworkDdkDevice::deviceId, 0x1234), IsEmpty(), 0))
        .Times(1);
    EXPECT_CALL(*mock.GetRefPtr(), SetTxTerminationMode(Field(&Hdi::NetworkDdkDevice::deviceId, 0x1234),
                                                        static_cast<uint32_t>(NETWORK_TX_TERMINATION_PADDING)))
        .Times(1);
    EXPECT_CALL(*mock.GetRefPtr(), Send(Field(&Hdi::NetworkDdkDevice::deviceId, 0x1234), SizeIs(14), 14, _)).Times(1);
    EXPECT_CALL(*mock.GetRefPtr(), GetStats(Field(&Hdi::NetworkDdkDevice::deviceId, 0x1234), _)).Times(1);
    EXPECT_CALL(*mock.GetRefPtr(), GetLastError(Field(&Hdi::NetworkDdkDevice::deviceId, 0x1234), _)).Times(1);
    EXPECT_CALL(*mock.GetRefPtr(),
                SendVendorRequest(Field(&Hdi::NetworkDdkDevice::deviceId, 0x1234), 0, 0, 0, 0, IsEmpty(), 0, _, _))
        .Times(1);
    ON_CALL(*mock.GetRefPtr(), GetProtocol(_, _)).WillByDefault(DoAll(SetArgReferee<1>(7u), Return(0)));
    ON_CALL(*mock.GetRefPtr(), GetCapabilities(_, _)).WillByDefault(DoAll(SetArgReferee<1>(0x23u), Return(0)));
    ON_CALL(*mock.GetRefPtr(), GetMtu(_, _)).WillByDefault(DoAll(SetArgReferee<1>(1500u), Return(0)));
    ON_CALL(*mock.GetRefPtr(), Send(_, _, _, _)).WillByDefault(DoAll(SetArgReferee<3>(14), Return(0)));
    for (int state = 0; state < 4; ++state) {
        Network_Device *d = state == 0 ? nullptr : &dev;
        if (state == 2)
            dev.connection.reset();
        if (state == 3) {
            dev.connection = g_connection;
            g_connection->remoteDied = true;
        }
        EXPECT_EQ((state == 0   ? OH_NETWORK_DDK_DEVICE_NOT_FOUND
                   : state == 1 ? OH_NETWORK_DDK_SUCCESS
                   : state == 2 ? OH_NETWORK_DDK_INIT_ERROR
                                : OH_NETWORK_DDK_SERVICE_ERROR),
                  OH_Network_Start(d));
        EXPECT_EQ((state == 0   ? OH_NETWORK_DDK_DEVICE_NOT_FOUND
                   : state == 1 ? OH_NETWORK_DDK_SUCCESS
                   : state == 2 ? OH_NETWORK_DDK_INIT_ERROR
                                : OH_NETWORK_DDK_SERVICE_ERROR),
                  OH_Network_Stop(d));
        EXPECT_EQ((state == 0   ? OH_NETWORK_DDK_DEVICE_NOT_FOUND
                   : state == 1 ? OH_NETWORK_DDK_SUCCESS
                   : state == 2 ? OH_NETWORK_DDK_INIT_ERROR
                                : OH_NETWORK_DDK_SERVICE_ERROR),
                  OH_Network_GetProtocol(d, &proto));
        if (state == 1) {
            EXPECT_EQ(7, static_cast<int>(proto));
        }
        EXPECT_EQ((state == 0   ? OH_NETWORK_DDK_DEVICE_NOT_FOUND
                   : state == 1 ? OH_NETWORK_DDK_SUCCESS
                   : state == 2 ? OH_NETWORK_DDK_INIT_ERROR
                                : OH_NETWORK_DDK_SERVICE_ERROR),
                  OH_Network_GetDeviceInfo(d, &info));
        EXPECT_EQ((state == 0   ? OH_NETWORK_DDK_DEVICE_NOT_FOUND
                   : state == 1 ? OH_NETWORK_DDK_SUCCESS
                   : state == 2 ? OH_NETWORK_DDK_INIT_ERROR
                                : OH_NETWORK_DDK_SERVICE_ERROR),
                  OH_Network_GetCapabilities(d, &value));
        if (state == 1) {
            EXPECT_EQ(0x23u, value);
        }
        EXPECT_EQ((state == 0   ? OH_NETWORK_DDK_DEVICE_NOT_FOUND
                   : state == 1 ? OH_NETWORK_DDK_IO_ERROR
                   : state == 2 ? OH_NETWORK_DDK_INIT_ERROR
                                : OH_NETWORK_DDK_SERVICE_ERROR),
                  OH_Network_GetMacAddr(d, mac));
        EXPECT_EQ((state == 0   ? OH_NETWORK_DDK_DEVICE_NOT_FOUND
                   : state == 1 ? OH_NETWORK_DDK_SUCCESS
                   : state == 2 ? OH_NETWORK_DDK_INIT_ERROR
                                : OH_NETWORK_DDK_SERVICE_ERROR),
                  OH_Network_SetMacAddr(d, mac));
        EXPECT_EQ((state == 0   ? OH_NETWORK_DDK_DEVICE_NOT_FOUND
                   : state == 1 ? OH_NETWORK_DDK_SUCCESS
                   : state == 2 ? OH_NETWORK_DDK_INIT_ERROR
                                : OH_NETWORK_DDK_SERVICE_ERROR),
                  OH_Network_GetMtu(d, &value));
        if (state == 1) {
            EXPECT_EQ(1500u, value);
        }
        EXPECT_EQ((state == 0   ? OH_NETWORK_DDK_INVALID_PARAMETER
                   : state == 1 ? OH_NETWORK_DDK_SUCCESS
                   : state == 2 ? OH_NETWORK_DDK_INIT_ERROR
                                : OH_NETWORK_DDK_SERVICE_ERROR),
                  OH_Network_GetLinkState(d, &link));
        EXPECT_EQ((state == 0   ? OH_NETWORK_DDK_DEVICE_NOT_FOUND
                   : state == 1 ? OH_NETWORK_DDK_SUCCESS
                   : state == 2 ? OH_NETWORK_DDK_INIT_ERROR
                                : OH_NETWORK_DDK_SERVICE_ERROR),
                  OH_Network_SetPacketFilter(d, 1));
        EXPECT_EQ((state == 0   ? OH_NETWORK_DDK_DEVICE_NOT_FOUND
                   : state == 1 ? OH_NETWORK_DDK_SUCCESS
                   : state == 2 ? OH_NETWORK_DDK_INIT_ERROR
                                : OH_NETWORK_DDK_SERVICE_ERROR),
                  OH_Network_SetMulticastFilter(d, nullptr, 0));
        EXPECT_EQ((state == 0   ? OH_NETWORK_DDK_INVALID_PARAMETER
                   : state == 1 ? OH_NETWORK_DDK_SUCCESS
                   : state == 2 ? OH_NETWORK_DDK_INIT_ERROR
                                : OH_NETWORK_DDK_SERVICE_ERROR),
                  OH_Network_SetTxTerminationMode(d, NETWORK_TX_TERMINATION_PADDING));
        EXPECT_EQ((state == 0   ? OH_NETWORK_DDK_INVALID_PARAMETER
                   : state == 1 ? OH_NETWORK_DDK_SUCCESS
                   : state == 2 ? OH_NETWORK_DDK_INIT_ERROR
                                : OH_NETWORK_DDK_SERVICE_ERROR),
                  OH_Network_Send(d, data, 14, &value));
        if (state == 1) {
            EXPECT_EQ(14u, value);
        }
        EXPECT_EQ(state == 0 ? OH_NETWORK_DDK_DEVICE_NOT_FOUND : OH_NETWORK_DDK_SUCCESS,
                  OH_Network_RegisterLinkCallback(d, nullptr, nullptr, nullptr));
        EXPECT_EQ(state == 0 ? OH_NETWORK_DDK_DEVICE_NOT_FOUND : OH_NETWORK_DDK_SUCCESS,
                  OH_Network_RegisterRxCallback(d, nullptr, nullptr, nullptr));
        EXPECT_EQ((state == 0   ? OH_NETWORK_DDK_NOT_SUPPORTED
                   : state == 1 ? OH_NETWORK_DDK_SUCCESS
                   : state == 2 ? OH_NETWORK_DDK_INIT_ERROR
                                : OH_NETWORK_DDK_SERVICE_ERROR),
                  OH_Network_GetStats(d, &stats));
        EXPECT_EQ((state == 0   ? OH_NETWORK_DDK_DEVICE_NOT_FOUND
                   : state == 1 ? OH_NETWORK_DDK_SUCCESS
                   : state == 2 ? OH_NETWORK_DDK_INIT_ERROR
                                : OH_NETWORK_DDK_SERVICE_ERROR),
                  OH_Network_GetLastError(d, &error));
        EXPECT_EQ((state == 0   ? OH_NETWORK_DDK_DEVICE_NOT_FOUND
                   : state == 1 ? OH_NETWORK_DDK_SUCCESS
                   : state == 2 ? OH_NETWORK_DDK_INIT_ERROR
                                : OH_NETWORK_DDK_SERVICE_ERROR),
                  OH_Network_SendVendorRequest(d, 0, 0, 0, 0, data, 0, &value));
    }
}
HWTEST_F(NetworkDdkTest, OutputsAndErrors, TestSize.Level1) {
    Network_Protocol proto = static_cast<Network_Protocol>(91);
    NetworkDeviceInfo info{};
    uint32_t value{};
    uint8_t mac[6]{};
    uint8_t data[1600]{};
    Network_LinkStateInfo link{};
    NetworkStats stats{};
    NetworkErrorDetail error{};
    Network_Device *d = &dev;
    info.vid = 72;
    stats.rxBytes = 73;
    error.nativeError = 74;
    EXPECT_CALL(*mock.GetRefPtr(), Start(_)).Times(1).WillOnce(Return(OH_NETWORK_DDK_IO_ERROR));
    EXPECT_CALL(*mock.GetRefPtr(), Stop(_)).Times(1).WillOnce(Return(OH_NETWORK_DDK_IO_ERROR));
    EXPECT_CALL(*mock.GetRefPtr(), GetProtocol(_, _)).Times(1).WillOnce(Return(OH_NETWORK_DDK_IO_ERROR));
    EXPECT_CALL(*mock.GetRefPtr(), GetDeviceInfo(_, _)).Times(1).WillOnce(Return(OH_NETWORK_DDK_IO_ERROR));
    EXPECT_CALL(*mock.GetRefPtr(), GetCapabilities(_, _)).Times(1).WillOnce(Return(OH_NETWORK_DDK_IO_ERROR));
    EXPECT_CALL(*mock.GetRefPtr(), GetMacAddr(_, _)).Times(1).WillOnce(Return(OH_NETWORK_DDK_IO_ERROR));
    EXPECT_CALL(*mock.GetRefPtr(), SetMacAddr(_, _)).Times(1).WillOnce(Return(OH_NETWORK_DDK_IO_ERROR));
    EXPECT_CALL(*mock.GetRefPtr(), GetMtu(_, _)).Times(1).WillOnce(Return(OH_NETWORK_DDK_IO_ERROR));
    EXPECT_CALL(*mock.GetRefPtr(), GetLinkState(_, _)).Times(1).WillOnce(Return(OH_NETWORK_DDK_IO_ERROR));
    EXPECT_CALL(*mock.GetRefPtr(), SetPacketFilter(_, _)).Times(1).WillOnce(Return(OH_NETWORK_DDK_IO_ERROR));
    EXPECT_CALL(*mock.GetRefPtr(), SetMulticastFilter(_, _, _)).Times(1).WillOnce(Return(OH_NETWORK_DDK_IO_ERROR));
    EXPECT_CALL(*mock.GetRefPtr(), Send(_, _, _, _)).Times(1).WillOnce(Return(OH_NETWORK_DDK_IO_ERROR));
    EXPECT_CALL(*mock.GetRefPtr(), GetStats(_, _)).Times(1).WillOnce(Return(OH_NETWORK_DDK_IO_ERROR));
    EXPECT_CALL(*mock.GetRefPtr(), GetLastError(_, _)).Times(1).WillOnce(Return(OH_NETWORK_DDK_IO_ERROR));
    EXPECT_CALL(*mock.GetRefPtr(), SendVendorRequest(_, _, _, _, _, _, _, _, _))
        .Times(1)
        .WillOnce(Return(OH_NETWORK_DDK_IO_ERROR));
    EXPECT_CALL(*mock.GetRefPtr(), SetTxTerminationMode(_, _)).Times(1).WillOnce(Return(OH_NETWORK_DDK_IO_ERROR));
    EXPECT_CALL(*mock.GetRefPtr(), UnsubscribeRx(_)).Times(1).WillOnce(Return(OH_NETWORK_DDK_IO_ERROR));
    EXPECT_CALL(*mock.GetRefPtr(), UnsubscribeLink(_)).Times(1).WillOnce(Return(OH_NETWORK_DDK_IO_ERROR));
    EXPECT_EQ(OH_NETWORK_DDK_IO_ERROR, OH_Network_Start(d));
    EXPECT_EQ(OH_NETWORK_DDK_IO_ERROR, OH_Network_Stop(d));
    EXPECT_EQ(OH_NETWORK_DDK_IO_ERROR, OH_Network_GetProtocol(d, &proto));
    EXPECT_EQ(OH_NETWORK_DDK_IO_ERROR, OH_Network_GetDeviceInfo(d, &info));
    EXPECT_EQ(OH_NETWORK_DDK_IO_ERROR, OH_Network_GetCapabilities(d, &value));
    EXPECT_EQ(OH_NETWORK_DDK_IO_ERROR, OH_Network_GetMacAddr(d, mac));
    EXPECT_EQ(OH_NETWORK_DDK_IO_ERROR, OH_Network_SetMacAddr(d, mac));
    EXPECT_EQ(OH_NETWORK_DDK_IO_ERROR, OH_Network_GetMtu(d, &value));
    EXPECT_EQ(OH_NETWORK_DDK_IO_ERROR, OH_Network_GetLinkState(d, &link));
    EXPECT_EQ(OH_NETWORK_DDK_IO_ERROR, OH_Network_SetPacketFilter(d, 1));
    EXPECT_EQ(OH_NETWORK_DDK_IO_ERROR, OH_Network_SetMulticastFilter(d, nullptr, 0));
    EXPECT_EQ(OH_NETWORK_DDK_IO_ERROR, OH_Network_SetTxTerminationMode(d, NETWORK_TX_TERMINATION_PADDING));
    EXPECT_EQ(OH_NETWORK_DDK_IO_ERROR, OH_Network_Send(d, data, 14, &value));
    EXPECT_EQ(0, OH_Network_RegisterLinkCallback(d, Link, Error, nullptr));
    EXPECT_EQ(0, OH_Network_RegisterRxCallback(d, Rx, Error, nullptr));
    EXPECT_EQ(OH_NETWORK_DDK_IO_ERROR, OH_Network_RegisterLinkCallback(d, nullptr, nullptr, nullptr));
    EXPECT_EQ(OH_NETWORK_DDK_IO_ERROR, OH_Network_RegisterRxCallback(d, nullptr, nullptr, nullptr));
    EXPECT_EQ(OH_NETWORK_DDK_IO_ERROR, OH_Network_GetStats(d, &stats));
    EXPECT_EQ(OH_NETWORK_DDK_IO_ERROR, OH_Network_GetLastError(d, &error));
    EXPECT_EQ(OH_NETWORK_DDK_IO_ERROR, OH_Network_SendVendorRequest(d, 0, 0, 0, 0, data, 0, &value));
    EXPECT_EQ(91, static_cast<int>(proto));
    EXPECT_EQ(72, info.vid);
    EXPECT_EQ(73u, stats.rxBytes);
    EXPECT_EQ(74, error.nativeError);
    EXPECT_EQ(0u, value);
    Mock::VerifyAndClearExpectations(mock.GetRefPtr());
    EXPECT_CALL(*mock.GetRefPtr(), GetMacAddr(_, _))
        .WillOnce(DoAll(SetArgReferee<1>(std::vector<uint8_t>{1, 2, 3, 4, 5, 6}), Return(0)));
    EXPECT_EQ(0, OH_Network_GetMacAddr(d, mac));
    EXPECT_EQ(6, mac[5]);
    EXPECT_CALL(*mock.GetRefPtr(), GetDeviceInfo(_, _))
        .WillOnce(DoAll(SetArgReferee<1>(Hdi::NetworkDeviceInfo{}), Return(0)));
    EXPECT_EQ(0, OH_Network_GetDeviceInfo(d, &info));
    EXPECT_CALL(*mock.GetRefPtr(), GetStats(_, _)).WillOnce(Return(0));
    EXPECT_EQ(0, OH_Network_GetStats(d, &stats));
    EXPECT_CALL(*mock.GetRefPtr(), GetLastError(_, _)).WillOnce(Return(0));
    EXPECT_EQ(0, OH_Network_GetLastError(d, &error));
}
HWTEST_F(NetworkDdkTest, ValidationAndCallbacks, TestSize.Level1) {
    Network_Device *d = &dev;
    uint8_t data[1600]{};
    uint8_t macs[65][6]{};
    uint32_t sent = 99;
    EXPECT_EQ(OH_NETWORK_DDK_INVALID_PARAMETER, OH_Network_Send(d, nullptr, 14, &sent));
    EXPECT_EQ(0u, sent);
    for (uint32_t n : {0u, 13u, 1515u})
        EXPECT_EQ(OH_NETWORK_DDK_INVALID_PARAMETER, OH_Network_Send(d, data, n, &sent));
    EXPECT_EQ(OH_NETWORK_DDK_INVALID_PARAMETER, OH_Network_Send(d, data, 14, nullptr));
    EXPECT_EQ(OH_NETWORK_DDK_INVALID_PARAMETER, OH_Network_SetMulticastFilter(d, nullptr, 1));
    EXPECT_EQ(OH_NETWORK_DDK_INVALID_PARAMETER, OH_Network_SetMulticastFilter(d, macs, 65));
    EXPECT_EQ(0, OH_Network_SetMulticastFilter(d, macs, 2));
    EXPECT_EQ(OH_NETWORK_DDK_INVALID_PARAMETER,
              OH_Network_SetTxTerminationMode(d, static_cast<Network_TxTerminationMode>(99)));
    EXPECT_EQ(0, OH_Network_SetTxTerminationMode(d, NETWORK_TX_TERMINATION_ZLP));
    EXPECT_EQ(OH_NETWORK_DDK_INVALID_PARAMETER, OH_Network_SendVendorRequest(d, 0, 0, 0, 0, data, 65536, &sent));
    EXPECT_EQ(OH_NETWORK_DDK_INVALID_PARAMETER, OH_Network_SendVendorRequest(d, 0, 0, 0, 0, nullptr, 1, &sent));
    int count = 0;
    EXPECT_EQ(0, OH_Network_RegisterLinkCallback(d, Link, Error, &count));
    EXPECT_EQ(OH_NETWORK_DDK_DEVICE_BUSY, OH_Network_RegisterLinkCallback(d, Link, Error, &count));
    EXPECT_EQ(0, OH_Network_RegisterLinkCallback(d, nullptr, nullptr, nullptr));
    EXPECT_EQ(0, OH_Network_RegisterRxCallback(d, Rx, Error, &count));
    EXPECT_EQ(OH_NETWORK_DDK_DEVICE_BUSY, OH_Network_RegisterRxCallback(d, Rx, Error, &count));
    EXPECT_EQ(0, OH_Network_RegisterRxCallback(d, nullptr, nullptr, nullptr));
    EXPECT_EQ(OH_NETWORK_DDK_INVALID_PARAMETER, OH_Network_RegisterRxCallback(d, Rx, nullptr, nullptr));
    EXPECT_EQ(OH_NETWORK_DDK_INVALID_PARAMETER, OH_Network_RegisterLinkCallback(d, nullptr, Error, nullptr));
    for (int e : {OH_NETWORK_DDK_NO_PERM, OH_NETWORK_DDK_DEVICE_NOT_FOUND, OH_NETWORK_DDK_DEVICE_BUSY,
                  OH_NETWORK_DDK_NOT_SUPPORTED, OH_NETWORK_DDK_IO_ERROR, OH_NETWORK_DDK_MEMORY_ERROR,
                  OH_NETWORK_DDK_SERVICE_ERROR}) {
        ON_CALL(*mock.GetRefPtr(), SubscribeLink(_)).WillByDefault(Return(e));
        EXPECT_EQ(e, OH_Network_RegisterLinkCallback(d, Link, Error, &count));

        ON_CALL(*mock.GetRefPtr(), SubscribeRx(_, _)).WillByDefault(Return(e));
        EXPECT_EQ(e, OH_Network_RegisterRxCallback(d, Rx, Error, &count));
    }
}
// 驱动扩展已构造 DDK 标识，C API 将完整的总线号和设备地址原样交给代理。
HWTEST_F(NetworkDdkTest, OpenForwardsUsbBusAndAddress, TestSize.Level1) {
    constexpr uint64_t deviceId = (uint64_t{7} << 32) | 2;
    EXPECT_CALL(*mock.GetRefPtr(), Open(deviceId, _, _)).WillOnce(Return(0));
    Network_Device *device = nullptr;
    ASSERT_EQ(OH_Network_Open(deviceId, &device), 0);
    ASSERT_NE(device, nullptr);
    EXPECT_EQ(OH_Network_Close(&device), 0);
}
HWTEST_F(NetworkDdkTest, OpenCloseAndTranslation, TestSize.Level1) {
    EXPECT_EQ(OH_NETWORK_DDK_DEVICE_NOT_FOUND, OH_Network_Open(1, nullptr));
    Network_Device *p = nullptr;
    EXPECT_EQ(0, OH_Network_Open(1, &p));
    ASSERT_NE(nullptr, p);
    EXPECT_EQ(0, OH_Network_Close(&p));
    EXPECT_EQ(nullptr, p);
    EXPECT_EQ(OH_NETWORK_DDK_DEVICE_NOT_FOUND, OH_Network_Close(&p));
    EXPECT_EQ(OH_NETWORK_DDK_DEVICE_NOT_FOUND, OH_Network_Close(nullptr));
    for (int e : std::vector<int>{HDF_ERR_INVALID_PARAM, HDF_ERR_NOT_SUPPORT, HDF_ERR_TIMEOUT, HDF_ERR_DEVICE_BUSY,
                                  OH_IPC_ERROR_CODE_BASE}) {
        ON_CALL(*mock.GetRefPtr(), Open(_, _, _)).WillByDefault(Return(e));
        EXPECT_NE(0, OH_Network_Open(1, &p));
    }
    p = NewNetworkDevice();
    EXPECT_NE(0, OH_Network_Close(&p));
    p->connection = g_connection;
    ON_CALL(*mock.GetRefPtr(), Close(_)).WillByDefault(Return(OH_NETWORK_DDK_IO_ERROR));
    EXPECT_NE(0, OH_Network_Close(&p));
    g_connection->remoteDied = true;
    EXPECT_EQ(0, OH_Network_Close(&p));
    DeleteNetworkDevice(&p);
    EXPECT_EQ(0, TransToDdkErrCode(0));
    EXPECT_EQ(999, TransToDdkErrCode(999));
    EXPECT_EQ(OH_NETWORK_DDK_SERVICE_ERROR, TransToDdkErrCode(OH_IPC_ERROR_CODE_MAX));
}

// 主机替身提供注册故障注入，检查初始化和释放的状态变化。

HWTEST_F(NetworkDdkTest, InitAndRelease, TestSize.Level1) {
    EXPECT_EQ(0, OH_Network_Init());
    EXPECT_EQ(0, OH_Network_Release());
    EXPECT_EQ(OH_NETWORK_DDK_INIT_ERROR, OH_Network_Release());
    Hdi::NetworkTestPeripheralDdk::service = nullptr;
    EXPECT_EQ(OH_NETWORK_DDK_INIT_ERROR, OH_Network_Init());
    Hdi::NetworkTestPeripheralDdk::service = mock;
    Hdi::NetworkTestPeripheralDdk::remote = nullptr;
    EXPECT_EQ(OH_NETWORK_DDK_INIT_ERROR, OH_Network_Init());
    Hdi::NetworkTestPeripheralDdk::remote = new NetworkTestRemote();
    ON_CALL(*mock.GetRefPtr(), Init()).WillByDefault(Return(OH_NETWORK_DDK_IO_ERROR));
    EXPECT_EQ(OH_NETWORK_DDK_IO_ERROR, OH_Network_Init());
    ON_CALL(*mock.GetRefPtr(), Init()).WillByDefault(Return(0));
    for (int n : {0, 1}) {
        failAllocation = n;
        EXPECT_EQ(OH_NETWORK_DDK_MEMORY_ERROR, OH_Network_Init());
    }
    NetworkTestRemote::addResult = false;
    EXPECT_EQ(OH_NETWORK_DDK_INIT_ERROR, OH_Network_Init());
    NetworkTestRemote::addResult = true;
    EXPECT_EQ(0, OH_Network_Init());
    g_connection->remoteDied = true;
    EXPECT_EQ(0, OH_Network_Init());
    EXPECT_EQ(0, OH_Network_Release());
    Hdi::NetworkTestPeripheralDdk::service = nullptr;
    Hdi::NetworkTestPeripheralDdk::remote = nullptr;
}
HWTEST_F(NetworkDdkTest, DeathIdentityAndAllocation, TestSize.Level1) {
    auto c = g_connection;
    sptr<IRemoteObject> remote = new NetworkTestRemote();
    sptr<IRemoteObject::DeathRecipient> recipient = new NetworkDdkDeathRecipient(c);
    recipient->OnRemoteDied(wptr<IRemoteObject>(remote));
    EXPECT_FALSE(c->remoteDied);
    c->registration = {remote, recipient};
    sptr<IRemoteObject> other = new NetworkTestRemote();
    recipient->OnRemoteDied(wptr<IRemoteObject>(other));
    EXPECT_FALSE(c->remoteDied);
    recipient->OnRemoteDied(wptr<IRemoteObject>(remote));
    EXPECT_TRUE(c->remoteDied);
    auto expired = std::make_shared<NetworkConnection>();
    NetworkDdkDeathRecipient gone(expired);
    expired.reset();
    gone.OnRemoteDied(wptr<IRemoteObject>(remote));
    Network_Device *p = nullptr;
    failAllocation = 0;
    EXPECT_EQ(OH_NETWORK_DDK_MEMORY_ERROR, OH_Network_Open(1, &p));
    g_connection = std::make_shared<NetworkConnection>();
    dev.connection = g_connection;
    EXPECT_EQ(OH_NETWORK_DDK_SERVICE_ERROR, CheckConnection(c));
    EXPECT_EQ(OH_NETWORK_DDK_INIT_ERROR, CheckConnection(nullptr));
    c->remoteDied = false;
    EXPECT_EQ(OH_NETWORK_DDK_SERVICE_ERROR, CheckConnection(c));
}
HWTEST_F(NetworkDdkTest, VendorTransferValidation, TestSize.Level1) {
    uint8_t data[16]{};
    uint32_t transferred = 0;
    for (int n : {-1, 17, 2, 0}) {
        ON_CALL(*mock.GetRefPtr(), SendVendorRequest(_, _, _, _, _, _, _, _, _))
            .WillByDefault(DoAll(SetArgReferee<7>(std::vector<uint8_t>{1, 2}), SetArgReferee<8>(n), Return(0)));
        EXPECT_EQ(n == 2 ? 0 : OH_NETWORK_DDK_SERVICE_ERROR,
                  OH_Network_SendVendorRequest(&dev, 128, 0, 0, 0, data, 16, &transferred));
    }
    ON_CALL(*mock.GetRefPtr(), SendVendorRequest(_, _, _, _, _, _, _, _, _))
        .WillByDefault(DoAll(SetArgReferee<7>(std::vector<uint8_t>{}), SetArgReferee<8>(0), Return(0)));
    EXPECT_EQ(0, OH_Network_SendVendorRequest(&dev, 128, 0, 0, 0, data, 16, nullptr));
    EXPECT_EQ(0, OH_Network_SendVendorRequest(&dev, 0, 0, 0, 0, data, 16, nullptr));
    EXPECT_EQ(0, OH_Network_SendVendorRequest(&dev, 0, 0, 0, 0, nullptr, 0, &transferred));
}
HWTEST_F(NetworkDdkTest, NullOutputsAndCopiedMetadata, TestSize.Level1) {
    Network_Device *d = &dev;
    EXPECT_EQ(OH_NETWORK_DDK_DEVICE_NOT_FOUND, OH_Network_GetProtocol(d, nullptr));
    EXPECT_EQ(OH_NETWORK_DDK_DEVICE_NOT_FOUND, OH_Network_GetDeviceInfo(d, nullptr));
    EXPECT_EQ(OH_NETWORK_DDK_DEVICE_NOT_FOUND, OH_Network_GetCapabilities(d, nullptr));
    EXPECT_EQ(OH_NETWORK_DDK_DEVICE_NOT_FOUND, OH_Network_GetMacAddr(d, nullptr));
    EXPECT_EQ(OH_NETWORK_DDK_DEVICE_NOT_FOUND, OH_Network_SetMacAddr(d, nullptr));
    EXPECT_EQ(OH_NETWORK_DDK_DEVICE_NOT_FOUND, OH_Network_GetMtu(d, nullptr));
    EXPECT_EQ(OH_NETWORK_DDK_INVALID_PARAMETER, OH_Network_GetLinkState(d, nullptr));
    EXPECT_EQ(OH_NETWORK_DDK_NOT_SUPPORTED, OH_Network_GetStats(d, nullptr));
    EXPECT_EQ(OH_NETWORK_DDK_DEVICE_NOT_FOUND, OH_Network_GetLastError(d, nullptr));
    Hdi::NetworkDeviceInfo source{};
    source.mac = {1, 2, 3, 4, 5, 6, 7};
    source.vid = 123;
    source.maxFrameSize = 1514;
    ON_CALL(*mock.GetRefPtr(), GetDeviceInfo(_, _)).WillByDefault(DoAll(SetArgReferee<1>(source), Return(0)));
    NetworkDeviceInfo out{};
    EXPECT_EQ(0, OH_Network_GetDeviceInfo(d, &out));
    EXPECT_EQ(123, out.vid);
    EXPECT_EQ(6, out.mac[5]);
    EXPECT_EQ(1514u, out.maxFrameSize);
    source.mac = {1, 2};
    ON_CALL(*mock.GetRefPtr(), GetDeviceInfo(_, _)).WillByDefault(DoAll(SetArgReferee<1>(source), Return(0)));
    EXPECT_EQ(0, OH_Network_GetDeviceInfo(d, &out));
}

// 通过真实工作线程验证帧边界和错误通知的顺序。
struct DeliveryLog {
    std::vector<uint8_t> firstBytes;
    std::promise<int32_t> done;
    static void Frame(void* ctx, const uint8_t* data, uint32_t)
    {
        static_cast<DeliveryLog*>(ctx)->firstBytes.push_back(data[0]);
    }
    static void Failed(void* ctx, int32_t code)
    {
        static_cast<DeliveryLog*>(ctx)->done.set_value(code);
    }
    static void Event(void* ctx, Network_LinkEventType type, const Network_LinkStateInfo* info)
    {
        auto* log = static_cast<DeliveryLog*>(ctx);
        log->firstBytes.push_back(static_cast<uint8_t>(info->linkState));
        if (type == NETWORK_LINK_EVENT_MONITOR_FAILED) {
            log->done.set_value(0);
        }
    }
};

HWTEST_F(NetworkDdkTest, BatchAndMalformedReply, TestSize.Level1)
{
    DeliveryLog log;
    auto done = log.done.get_future();
    EXPECT_CALL(*mock.GetRefPtr(), SubscribeRx(_, _)).WillOnce(DoAll(SetArgReferee<1>(false), Return(0)));
    EXPECT_CALL(*mock.GetRefPtr(), ReadRxWait(_, _, _, _))
        .WillOnce(DoAll(SetArgReferee<3>(Hdi::NETWORK_READ_CONTINUE), Return(0)))
        .WillOnce(DoAll(SetArgReferee<1>(std::vector<uint8_t>{3, 4, 5}),
                        SetArgReferee<2>(std::vector<uint32_t>{2, 1}),
                        SetArgReferee<3>(Hdi::NETWORK_READ_READY),
                        Return(0)))
        .WillOnce(DoAll(SetArgReferee<1>(std::vector<uint8_t>{8, 9}),
                        SetArgReferee<2>(std::vector<uint32_t>{1, 2}),
                        SetArgReferee<3>(Hdi::NETWORK_READ_READY),
                        Return(0)));
    EXPECT_EQ(0, OH_Network_RegisterRxCallback(&dev, DeliveryLog::Frame, DeliveryLog::Failed, &log));
    EXPECT_EQ(0, OH_Network_Start(&dev));
    auto result = done.wait_for(std::chrono::seconds(3));
    EXPECT_EQ(0, OH_Network_RegisterRxCallback(&dev, nullptr, nullptr, nullptr));
    ASSERT_EQ(result, std::future_status::ready);
    EXPECT_EQ(done.get(), OH_NETWORK_DDK_SERVICE_ERROR);
    EXPECT_THAT(log.firstBytes, ElementsAre(3, 5));
}

HWTEST_F(NetworkDdkTest, MonitorFaultIsTerminalEvent, TestSize.Level1)
{
    DeliveryLog log;
    auto done = log.done.get_future();
    EXPECT_CALL(*mock.GetRefPtr(), ReadLinkWait(_, _, _, _))
        .WillOnce(DoAll(SetArgReferee<1>(1u),
                        SetArgReferee<2>(Hdi::NetworkLinkStateInfo{2, 1}),
                        SetArgReferee<3>(Hdi::NETWORK_READ_READY),
                        Return(0)));
    EXPECT_EQ(0, OH_Network_RegisterLinkCallback(&dev, DeliveryLog::Event, DeliveryLog::Failed, &log));
    auto result = done.wait_for(std::chrono::seconds(3));
    EXPECT_EQ(0, OH_Network_RegisterLinkCallback(&dev, nullptr, nullptr, nullptr));
    ASSERT_EQ(result, std::future_status::ready);
    EXPECT_EQ(done.get(), 0);
    EXPECT_THAT(log.firstBytes, ElementsAre(2));
}

HWTEST_F(NetworkDdkTest, UnknownRegistrationAndUnsubscribeRetry, TestSize.Level1)
{
    constexpr int32_t ipcFailedReply = 29201;
    EXPECT_CALL(*mock.GetRefPtr(), SubscribeRx(_, _)).WillOnce(Return(ipcFailedReply));
    EXPECT_CALL(*mock.GetRefPtr(), UnsubscribeRx(_)).WillOnce(Return(ipcFailedReply)).WillOnce(Return(0));
    EXPECT_EQ(OH_NETWORK_DDK_SERVICE_ERROR, OH_Network_RegisterRxCallback(&dev, Rx, Error, nullptr));
    EXPECT_TRUE(g_connection->listeners.empty());
    EXPECT_EQ(OH_NETWORK_DDK_SERVICE_ERROR, OH_Network_RegisterRxCallback(&dev, nullptr, nullptr, nullptr));
    EXPECT_EQ(OH_NETWORK_DDK_DEVICE_BUSY, OH_Network_RegisterRxCallback(&dev, Rx, Error, nullptr));
    EXPECT_EQ(0, OH_Network_RegisterRxCallback(&dev, nullptr, nullptr, nullptr));
}

HWTEST_F(NetworkDdkTest, ServiceDeathWakesPausedReceiver, TestSize.Level1)
{
    DeliveryLog log;
    auto done = log.done.get_future();
    sptr<IRemoteObject> remote = new NetworkTestRemote();
    sptr<IRemoteObject::DeathRecipient> recipient = new NetworkDdkDeathRecipient(g_connection);
    g_connection->registration = {remote, recipient};
    EXPECT_CALL(*mock.GetRefPtr(), SubscribeRx(_, _)).WillOnce(DoAll(SetArgReferee<1>(false), Return(0)));
    EXPECT_CALL(*mock.GetRefPtr(), ReadRxWait(_, _, _, _)).Times(0);
    EXPECT_CALL(*mock.GetRefPtr(), UnsubscribeRx(_)).Times(0);
    EXPECT_EQ(0, OH_Network_RegisterRxCallback(&dev, Rx, DeliveryLog::Failed, &log));
    recipient->OnRemoteDied(wptr<IRemoteObject>(remote));
    auto result = done.wait_for(std::chrono::seconds(3));
    EXPECT_EQ(0, OH_Network_RegisterRxCallback(&dev, nullptr, nullptr, nullptr));
    ASSERT_EQ(result, std::future_status::ready);
    EXPECT_EQ(done.get(), OH_NETWORK_DDK_SERVICE_ERROR);
}

struct BlockingFrame {
    std::promise<void> entered;
    std::promise<void> resume;
    std::atomic<uint32_t> frames{0};
    static void Receive(void* ctx, const uint8_t*, uint32_t)
    {
        auto& frame = *static_cast<BlockingFrame*>(ctx);
        if (++frame.frames == 1) {
            frame.entered.set_value();
            frame.resume.get_future().wait();
        }
    }
};

// Stop 等待在途回调，并丢弃同批剩余帧。
HWTEST_F(NetworkDdkTest, StopWaitsForActiveFrameAndSkipsRemainder, TestSize.Level1)
{
    BlockingFrame block;
    auto entered = block.entered.get_future();
    std::promise<void> stopCalled;
    auto stopping = stopCalled.get_future();
    EXPECT_CALL(*mock.GetRefPtr(), ReadRxWait(_, _, _, _))
        .WillOnce(DoAll(SetArgReferee<1>(std::vector<uint8_t>{8, 9}),
                        SetArgReferee<2>(std::vector<uint32_t>{1, 1}),
                        SetArgReferee<3>(Hdi::NETWORK_READ_READY),
                        Return(0)));
    EXPECT_CALL(*mock.GetRefPtr(), Stop(_)).WillOnce(Invoke([&](const Hdi::NetworkDdkDevice&) {
        stopCalled.set_value();
        return 0;
    }));
    EXPECT_EQ(0, OH_Network_RegisterRxCallback(&dev, BlockingFrame::Receive, Error, &block));
    EXPECT_EQ(entered.wait_for(std::chrono::seconds(3)), std::future_status::ready);
    auto stop = std::async(std::launch::async, [&] { return OH_Network_Stop(&dev); });
    EXPECT_EQ(stopping.wait_for(std::chrono::seconds(3)), std::future_status::ready);
    EXPECT_EQ(stop.wait_for(std::chrono::milliseconds(10)), std::future_status::timeout);
    block.resume.set_value();
    EXPECT_EQ(stop.get(), 0);
    EXPECT_EQ(0, OH_Network_RegisterRxCallback(&dev, nullptr, nullptr, nullptr));
    EXPECT_EQ(block.frames.load(), 1u);
}

// 注册成功后即使注销响应丢失，原上下文也能立即释放，重试只请求远端。
HWTEST_F(NetworkDdkTest, UnsubscribeSuppressesInFlightFailure, TestSize.Level1)
{
    std::promise<void> entered;
    std::promise<void> wake;
    auto reading = entered.get_future();
    auto pending = wake.get_future();
    DeliveryLog log;
    auto done = log.done.get_future();
    EXPECT_CALL(*mock.GetRefPtr(), ReadLinkWait(_, _, _, _))
        .WillOnce(Invoke([&](const Hdi::NetworkDdkDevice&, uint32_t&, Hdi::NetworkLinkStateInfo&, uint32_t&) {
            entered.set_value();
            pending.wait_for(std::chrono::seconds(3));
            return OH_NETWORK_DDK_SERVICE_ERROR;
        }));
    EXPECT_CALL(*mock.GetRefPtr(), UnsubscribeLink(_))
        .WillOnce(Invoke([&](const Hdi::NetworkDdkDevice&) {
            wake.set_value();
            return OH_NETWORK_DDK_SERVICE_ERROR;
        }))
        .WillOnce(Return(0));
    EXPECT_EQ(0, OH_Network_RegisterLinkCallback(&dev, DeliveryLog::Event, DeliveryLog::Failed, &log));
    EXPECT_EQ(reading.wait_for(std::chrono::seconds(3)), std::future_status::ready);
    EXPECT_EQ(OH_NETWORK_DDK_SERVICE_ERROR, OH_Network_RegisterLinkCallback(&dev, nullptr, nullptr, nullptr));
    EXPECT_TRUE(g_connection->listeners.empty());
    EXPECT_EQ(done.wait_for(std::chrono::milliseconds(0)), std::future_status::timeout);
    EXPECT_EQ(OH_NETWORK_DDK_DEVICE_BUSY, OH_Network_RegisterLinkCallback(&dev, Link, Error, nullptr));
    EXPECT_EQ(0, OH_Network_RegisterLinkCallback(&dev, nullptr, nullptr, nullptr));
}

HWTEST_F(NetworkDdkTest, TwoSubscriptionsNotifyOnceOnDeath, TestSize.Level1)
{
    DeliveryLog rx;
    DeliveryLog link;
    auto rxDone = rx.done.get_future();
    auto linkDone = link.done.get_future();
    sptr<IRemoteObject> remote = new NetworkTestRemote();
    sptr<IRemoteObject::DeathRecipient> recipient = new NetworkDdkDeathRecipient(g_connection);
    g_connection->registration = {remote, recipient};
    EXPECT_CALL(*mock.GetRefPtr(), SubscribeRx(_, _)).WillOnce(DoAll(SetArgReferee<1>(false), Return(0)));
    EXPECT_CALL(*mock.GetRefPtr(), ReadLinkWait(_, _, _, _))
        .WillRepeatedly(
            Invoke([](const Hdi::NetworkDdkDevice&, uint32_t&, Hdi::NetworkLinkStateInfo&, uint32_t& state) {
                state = Hdi::NETWORK_READ_CONTINUE;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
                return 0;
            }));
    EXPECT_EQ(0, OH_Network_RegisterRxCallback(&dev, DeliveryLog::Frame, DeliveryLog::Failed, &rx));
    EXPECT_EQ(0, OH_Network_RegisterLinkCallback(&dev, DeliveryLog::Event, DeliveryLog::Failed, &link));
    recipient->OnRemoteDied(wptr<IRemoteObject>(remote));
    auto a = rxDone.wait_for(std::chrono::seconds(3));
    auto b = linkDone.wait_for(std::chrono::seconds(3));
    EXPECT_EQ(0, OH_Network_RegisterRxCallback(&dev, nullptr, nullptr, nullptr));
    EXPECT_EQ(0, OH_Network_RegisterLinkCallback(&dev, nullptr, nullptr, nullptr));
    ASSERT_EQ(a, std::future_status::ready);
    ASSERT_EQ(b, std::future_status::ready);
    EXPECT_EQ(rxDone.get(), OH_NETWORK_DDK_SERVICE_ERROR);
    EXPECT_EQ(linkDone.get(), OH_NETWORK_DDK_SERVICE_ERROR);
    EXPECT_TRUE(g_connection->listeners.empty());
}

HWTEST_F(NetworkDdkTest, ThreadCreationFailureRemovesListenerAndReturnsCode, TestSize.Level1)
{
    EXPECT_CALL(*mock.GetRefPtr(), SubscribeRx(_, _)).Times(0);
    EXPECT_CALL(*mock.GetRefPtr(), SubscribeLink(_)).Times(0);
    int calls = 0;
    for (int error : {ENOMEM, EAGAIN, EPERM}) {
        g_threadCreateError = error;
        int32_t expected = error == ENOMEM ? OH_NETWORK_DDK_MEMORY_ERROR : OH_NETWORK_DDK_IO_ERROR;
        EXPECT_EQ(OH_Network_RegisterRxCallback(&dev, Rx, Error, &calls), expected);
        EXPECT_TRUE(g_connection->listeners.empty());
        EXPECT_EQ(OH_Network_RegisterLinkCallback(&dev, Link, Error, &calls), expected);
        EXPECT_TRUE(g_connection->listeners.empty());
    }
    g_threadCreateError = 0;
    EXPECT_EQ(calls, 0);
}
