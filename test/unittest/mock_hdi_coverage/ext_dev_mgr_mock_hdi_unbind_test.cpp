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

#include <gtest/gtest.h>

#include "edm_errors.h"
#include "hilog_wrapper.h"
#include "bus_extension_core.h"
#include "bundle_update_callback.h"
#include "dev_change_callback.h"
#include "etx_device_mgr.h"
#include "ext_object.h"
#include "ibus_extension.h"
#include "mock_hdi_test_helper.h"

namespace OHOS {
namespace ExternalDeviceManager {
using namespace std;
using namespace testing::ext;

namespace {
constexpr uint32_t TEST_BUS_DEVICE_ID = 1;
constexpr uint64_t TEST_DEVICE_ID = 1;
constexpr uint64_t TEST_DEVICE_ID2 = 2;
constexpr uint32_t TEST_CALLING_TOKEN_ID = 100;
// production key format: bundleName + Device::GetStiching() + driverName,
// and the separator is defined in etx_device_mgr.cpp ("-" currently)
inline const std::string KeyOf(const std::string &bundle, const std::string &driver)
{
    return bundle + Device::GetStiching() + driver;
}
} // namespace

class DeviceManagerCallbackMockTest : public testing::Test {
public:
    static void SetUpTestSuite()
    {
        // DriverInfo::UnSerialize resolves the bus through BusExtensionCore,
        // so a lightweight USB bus extension must be registered once
        BusExtensionCore::GetInstance().Register(BusType::BUS_TYPE_USB, make_shared<FakeUsbBusExtension>());
    }

    void SetUp() override
    {
        ClearMaps(ExtDeviceManager::GetInstance());
    }
    void TearDown() override
    {
        ClearMaps(ExtDeviceManager::GetInstance());
    }

    static void ClearMaps(ExtDeviceManager &instance)
    {
        unordered_map<BusType, unordered_map<uint64_t, shared_ptr<Device>>> deviceMap;
        instance.deviceMap_ = deviceMap;
        unordered_map<string, unordered_set<uint64_t>> bundleMap;
        instance.bundleMatchMap_ = bundleMap;
    }

    // register a mock device through the real DevChangeCallback pipeline and
    // return its device id as computed by the public DeviceInfo constructor
    static uint64_t RegisterTestDevice()
    {
        auto callback = make_shared<DevChangeCallback>();
        auto deviceInfo = make_shared<DeviceInfo>(TEST_BUS_DEVICE_ID, BusType::BUS_TYPE_TEST, "mockDevice");
        uint64_t deviceId = deviceInfo->GetDeviceId();
        int32_t ret = callback->OnDeviceAdd(deviceInfo);
        if (ret != EDM_OK) {
            return 0;
        }
        if (ExtDeviceManager::GetInstance().QueryDevicesById(deviceId).empty()) {
            return 0;
        }
        return deviceId;
    }

    // remove the mock device through the public unregistration pipeline
    static void UnregisterTestDevice(uint64_t deviceId)
    {
        auto callback = make_shared<DevChangeCallback>();
        auto deviceInfo = make_shared<DeviceInfo>(TEST_BUS_DEVICE_ID, BusType::BUS_TYPE_TEST, "mockDevice");
        if (deviceInfo->GetDeviceId() != deviceId) {
            return;
        }
        callback->OnDeviceRemove(deviceInfo);
    }
};

// ============================================================================
// ============================================================================

HWTEST_F(DeviceManagerCallbackMockTest, OnBundlesUpdatedRemoveEntry001, TestSize.Level1)
{
    ExtDeviceManager &extMgr = ExtDeviceManager::GetInstance();
    const std::string myKey = KeyOf("myBundle", "driverA");
    const std::string otherKey = KeyOf("otherBundle", "driverB");
    extMgr.bundleMatchMap_[myKey] = {TEST_DEVICE_ID};
    extMgr.bundleMatchMap_[otherKey] = {TEST_DEVICE_ID2};
    ASSERT_EQ(extMgr.bundleMatchMap_.size(), static_cast<size_t>(2));

    BundleUpdateCallback callback;
    callback.OnBundlesUpdated("myBundle");

    // entries prefixed with myBundle are removed, others kept
    EXPECT_EQ(extMgr.bundleMatchMap_.count(myKey), static_cast<size_t>(0));
    EXPECT_EQ(extMgr.bundleMatchMap_.count(otherKey), static_cast<size_t>(1));
}

HWTEST_F(DeviceManagerCallbackMockTest, OnBundlesUpdatedClearAll002, TestSize.Level1)
{
    ExtDeviceManager &extMgr = ExtDeviceManager::GetInstance();
    extMgr.bundleMatchMap_[KeyOf("myBundle", "driverA")] = {TEST_DEVICE_ID};
    extMgr.bundleMatchMap_[KeyOf("otherBundle", "driverB")] = {TEST_DEVICE_ID2};

    BundleUpdateCallback callback;
    callback.OnBundlesUpdated("");

    EXPECT_TRUE(extMgr.bundleMatchMap_.empty());
}

HWTEST_F(DeviceManagerCallbackMockTest, OnBundlesUpdatedUnknownBundle003, TestSize.Level1)
{
    ExtDeviceManager &extMgr = ExtDeviceManager::GetInstance();
    extMgr.bundleMatchMap_[KeyOf("myBundle", "driverA")] = {TEST_DEVICE_ID};

    BundleUpdateCallback callback;
    callback.OnBundlesUpdated("noSuchBundle");

    // unknown bundle name does not touch existing entries
    EXPECT_EQ(extMgr.bundleMatchMap_.size(), static_cast<size_t>(1));
}

HWTEST_F(DeviceManagerCallbackMockTest, OnBundlesReseted001, TestSize.Level1)
{
    ExtDeviceManager &extMgr = ExtDeviceManager::GetInstance();
    uint64_t deviceId = RegisterTestDevice();
    ASSERT_NE(deviceId, static_cast<uint64_t>(0));
    auto devices = extMgr.QueryDevicesById(deviceId);
    ASSERT_EQ(devices.size(), static_cast<size_t>(1));
    const std::string myKey = KeyOf("myBundle", "driverA");
    devices[0]->AddBundleInfo(myKey, make_shared<DriverInfo>("myBundle", "driverA"));
    extMgr.bundleMatchMap_[myKey] = {TEST_DEVICE_ID};
    ASSERT_EQ(extMgr.bundleMatchMap_.size(), static_cast<size_t>(1));

    BundleUpdateCallback callback;
    callback.OnBundlesReseted(100);

    EXPECT_TRUE(extMgr.bundleMatchMap_.empty());
}

// ============================================================================
// ============================================================================

HWTEST_F(DeviceManagerCallbackMockTest, DisConnectDeviceNoDevice001, TestSize.Level1)
{
    ExtDeviceManager &extMgr = ExtDeviceManager::GetInstance();
    int32_t ret = extMgr.DisConnectDevice(0x9999, TEST_CALLING_TOKEN_ID);
    EXPECT_EQ(ret, EDM_NOK);
}

HWTEST_F(DeviceManagerCallbackMockTest, DisConnectDeviceNoDriverInfo002, TestSize.Level1)
{
    ExtDeviceManager &extMgr = ExtDeviceManager::GetInstance();
    uint64_t deviceId = RegisterTestDevice();
    ASSERT_NE(deviceId, static_cast<uint64_t>(0));
    auto devices = extMgr.QueryDevicesById(deviceId);
    ASSERT_EQ(devices.size(), static_cast<size_t>(1));
    ASSERT_EQ(devices[0]->GetDriverInfo(), nullptr);

    int32_t ret = extMgr.DisConnectDevice(deviceId, TEST_CALLING_TOKEN_ID);
    EXPECT_EQ(ret, EDM_NOK);

    UnregisterTestDevice(deviceId);
}

HWTEST_F(DeviceManagerCallbackMockTest, DisConnectDeviceNotLaunchOnBind003, TestSize.Level1)
{
    ExtDeviceManager &extMgr = ExtDeviceManager::GetInstance();
    uint64_t deviceId = RegisterTestDevice();
    ASSERT_NE(deviceId, static_cast<uint64_t>(0));
    auto devices = extMgr.QueryDevicesById(deviceId);
    ASSERT_EQ(devices.size(), static_cast<size_t>(1));
    auto device = devices[0];
    ASSERT_NE(device, nullptr);
    device->AddBundleInfo(KeyOf("myBundle", "driverA"), make_shared<DriverInfo>("myBundle", "driverA"));
    ASSERT_NE(device->GetDriverInfo(), nullptr);
    ASSERT_FALSE(device->GetDriverInfo()->GetLaunchOnBind());

    int32_t ret = extMgr.DisConnectDevice(deviceId, TEST_CALLING_TOKEN_ID);
    EXPECT_EQ(ret, EDM_OK);

    UnregisterTestDevice(deviceId);
}

HWTEST_F(DeviceManagerCallbackMockTest, DisConnectDeviceLastCallerWithLaunchOnBind004, TestSize.Level1)
{
    ExtDeviceManager &extMgr = ExtDeviceManager::GetInstance();
    uint64_t deviceId = RegisterTestDevice();
    ASSERT_NE(deviceId, static_cast<uint64_t>(0));
    auto devices = extMgr.QueryDevicesById(deviceId);
    ASSERT_EQ(devices.size(), static_cast<size_t>(1));
    auto device = devices[0];
    ASSERT_NE(device, nullptr);
    // launch-on-bind driver built through the public serialization path
    auto drvInfo = BuildDriverInfo("usb", "8711", "24", true);
    ASSERT_NE(drvInfo, nullptr);
    device->AddBundleInfo(KeyOf("myBundle", "driverA"), drvInfo);
    ASSERT_TRUE(device->GetDriverInfo()->GetLaunchOnBind());

    int32_t ret = extMgr.DisConnectDevice(deviceId, TEST_CALLING_TOKEN_ID);
    // must not crash and the device must remain queryable
    (void)ret;
    EXPECT_FALSE(extMgr.QueryDevicesById(deviceId).empty());

    UnregisterTestDevice(deviceId);
}

// ============================================================================
// 3. GetTotalDeviceNum relative assertions (requires private=public;
//    this is the SA self-unload criterion, exercised via public mock pipeline)
// ============================================================================

/**
 * @brief GetTotalDeviceNum syncs with device add/remove through the public
 *        DevChangeCallback pipeline (relative: before/before+N, robust to
 *        any residue from previous cases in this process)
 */
HWTEST_F(DeviceManagerCallbackMockTest, GetTotalDeviceNumSyncsOnDeviceChange, TestSize.Level1)
{
    ExtDeviceManager &extMgr = ExtDeviceManager::GetInstance();
    const size_t before = extMgr.GetTotalDeviceNum();

    uint64_t deviceId = RegisterTestDevice();
    ASSERT_NE(deviceId, static_cast<uint64_t>(0));
    EXPECT_EQ(extMgr.GetTotalDeviceNum(), before + 1);

    UnregisterTestDevice(deviceId);
    EXPECT_EQ(extMgr.GetTotalDeviceNum(), before);
}

/**
 * @brief GetTotalDeviceNum unchanged when registering an already-registered device
 */
HWTEST_F(DeviceManagerCallbackMockTest, GetTotalDeviceNumIdempotentOnDuplicateRegister, TestSize.Level1)
{
    ExtDeviceManager &extMgr = ExtDeviceManager::GetInstance();
    uint64_t deviceId = RegisterTestDevice();
    ASSERT_NE(deviceId, static_cast<uint64_t>(0));
    const size_t before = extMgr.GetTotalDeviceNum();

    // register the same device again: count must not change
    auto callback = make_shared<DevChangeCallback>();
    auto deviceInfo = make_shared<DeviceInfo>(TEST_BUS_DEVICE_ID, BusType::BUS_TYPE_TEST, "mockDevice");
    ASSERT_EQ(callback->OnDeviceAdd(deviceInfo), EDM_OK);
    EXPECT_EQ(extMgr.GetTotalDeviceNum(), before);

    UnregisterTestDevice(deviceId);
}
} // namespace ExternalDeviceManager
} // namespace OHOS
