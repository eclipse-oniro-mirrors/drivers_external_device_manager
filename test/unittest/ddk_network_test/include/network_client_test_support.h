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

#pragma once
#include "v1_0/inetwork_peripheral_ddk.h"
#include <gmock/gmock.h>
namespace Hdi = OHOS::HDI::Usb::NetworkDdk::V1_0;
#include "ipc_object_stub.h"
// 服务边界由测试控制，完整客户端继续执行真实连接发布与解绑逻辑。
class NetworkTestRemote : public OHOS::IPCObjectStub {
  public:
    inline static bool addResult = true;
    bool AddDeathRecipient(const OHOS::sptr<OHOS::IRemoteObject::DeathRecipient> &) override {
        return addResult;
    }
    bool RemoveDeathRecipient(const OHOS::sptr<OHOS::IRemoteObject::DeathRecipient> &) override {
        return true;
    }
    int32_t OnRemoteRequest(uint32_t, OHOS::MessageParcel &, OHOS::MessageParcel &, OHOS::MessageOption &) override {
        return 0;
    }
};
namespace OHOS::HDI::Usb::NetworkDdk::V1_0 {
class NetworkTestPeripheralDdk : public INetworkPeripheralDdk {
  public:
    inline static OHOS::sptr<NetworkTestPeripheralDdk> service;
    inline static OHOS::sptr<OHOS::IRemoteObject> remote;
    static OHOS::sptr<NetworkTestPeripheralDdk> Get() {
        return service;
    }
};
} // namespace OHOS::HDI::Usb::NetworkDdk::V1_0
namespace OHOS::HDI {
template <class T> OHOS::sptr<OHOS::IRemoteObject> NetworkTestObjcast(const OHOS::sptr<T> &) {
    return Hdi::NetworkTestPeripheralDdk::remote;
}
} // namespace OHOS::HDI
#define INetworkPeripheralDdk NetworkTestPeripheralDdk
#define hdi_objcast NetworkTestObjcast
class MockNetworkDdk : public Hdi::INetworkPeripheralDdk {
  public:
    MOCK_METHOD(int32_t, Init, (), (override));
    MOCK_METHOD(int32_t, Release, (), (override));
    MOCK_METHOD(int32_t, Open,
                (uint64_t deviceId, OHOS::HDI::Usb::NetworkDdk::V1_0::NetworkDdkDevice &dev, uint32_t &maxFrameSize),
                (override));
    MOCK_METHOD(int32_t, Close, (const OHOS::HDI::Usb::NetworkDdk::V1_0::NetworkDdkDevice &dev), (override));
    MOCK_METHOD(int32_t, Start, (const OHOS::HDI::Usb::NetworkDdk::V1_0::NetworkDdkDevice &dev), (override));
    MOCK_METHOD(int32_t, Stop, (const OHOS::HDI::Usb::NetworkDdk::V1_0::NetworkDdkDevice &dev), (override));
    MOCK_METHOD(int32_t, GetProtocol,
                (const OHOS::HDI::Usb::NetworkDdk::V1_0::NetworkDdkDevice &dev, uint32_t &protocol), (override));
    MOCK_METHOD(int32_t, GetDeviceInfo,
                (const OHOS::HDI::Usb::NetworkDdk::V1_0::NetworkDdkDevice &dev,
                 OHOS::HDI::Usb::NetworkDdk::V1_0::NetworkDeviceInfo &info),
                (override));
    MOCK_METHOD(int32_t, GetCapabilities,
                (const OHOS::HDI::Usb::NetworkDdk::V1_0::NetworkDdkDevice &dev, uint32_t &capFlags), (override));
    MOCK_METHOD(int32_t, GetMacAddr,
                (const OHOS::HDI::Usb::NetworkDdk::V1_0::NetworkDdkDevice &dev, std::vector<uint8_t> &mac), (override));
    MOCK_METHOD(int32_t, SetMacAddr,
                (const OHOS::HDI::Usb::NetworkDdk::V1_0::NetworkDdkDevice &dev, const std::vector<uint8_t> &mac),
                (override));
    MOCK_METHOD(int32_t, GetMtu, (const OHOS::HDI::Usb::NetworkDdk::V1_0::NetworkDdkDevice &dev, uint32_t &mtu),
                (override));
    MOCK_METHOD(int32_t, GetLinkState,
                (const OHOS::HDI::Usb::NetworkDdk::V1_0::NetworkDdkDevice &dev,
                 OHOS::HDI::Usb::NetworkDdk::V1_0::NetworkLinkStateInfo &info),
                (override));
    MOCK_METHOD(int32_t, SetPacketFilter,
                (const OHOS::HDI::Usb::NetworkDdk::V1_0::NetworkDdkDevice &dev, uint16_t filterBitmap), (override));
    MOCK_METHOD(int32_t, SetMulticastFilter,
                (const OHOS::HDI::Usb::NetworkDdk::V1_0::NetworkDdkDevice &dev, const std::vector<uint8_t> &macList,
                 uint32_t count),
                (override));
    MOCK_METHOD(int32_t, Send,
                (const OHOS::HDI::Usb::NetworkDdk::V1_0::NetworkDdkDevice &dev, const std::vector<uint8_t> &data,
                 uint32_t len, int32_t &bytesSent),
                (override));
    MOCK_METHOD(int32_t, GetStats,
                (const OHOS::HDI::Usb::NetworkDdk::V1_0::NetworkDdkDevice &dev,
                 OHOS::HDI::Usb::NetworkDdk::V1_0::NetworkStats &stats),
                (override));
    MOCK_METHOD(int32_t, GetLastError,
                (const OHOS::HDI::Usb::NetworkDdk::V1_0::NetworkDdkDevice &dev,
                 OHOS::HDI::Usb::NetworkDdk::V1_0::NetworkErrorDetail &errorDetail),
                (override));
    MOCK_METHOD(int32_t, SendVendorRequest,
                (const OHOS::HDI::Usb::NetworkDdk::V1_0::NetworkDdkDevice &dev, uint8_t requestType, uint8_t request,
                 uint16_t value, uint16_t index, const std::vector<uint8_t> &data, uint32_t dataLen,
                 std::vector<uint8_t> &rxData, int32_t &bytesTransferred),
                (override));
    MOCK_METHOD(int32_t, SetTxTerminationMode,
                (const OHOS::HDI::Usb::NetworkDdk::V1_0::NetworkDdkDevice &dev, uint32_t mode), (override));
    MOCK_METHOD(int32_t, SubscribeRx, (const Hdi::NetworkDdkDevice&, bool&), (override));
    MOCK_METHOD(int32_t,
                ReadRxWait,
                (const Hdi::NetworkDdkDevice&, std::vector<uint8_t>&, std::vector<uint32_t>&, uint32_t&),
                (override));
    MOCK_METHOD(int32_t, UnsubscribeRx, (const Hdi::NetworkDdkDevice&), (override));
    MOCK_METHOD(int32_t, SubscribeLink, (const Hdi::NetworkDdkDevice&), (override));
    MOCK_METHOD(int32_t,
                ReadLinkWait,
                (const Hdi::NetworkDdkDevice&, uint32_t&, Hdi::NetworkLinkStateInfo&, uint32_t&),
                (override));
    MOCK_METHOD(int32_t, UnsubscribeLink, (const Hdi::NetworkDdkDevice&), (override));
};
