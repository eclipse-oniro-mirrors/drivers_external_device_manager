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
#ifdef EXTDEVMGR_USB_PASS_THROUGH
#include "usb_host_impl_mock.h"
#else
#include "usb_impl_mock.h"
#endif
#include "usb_ddk_service_mock.h"
#include "bus_extension_core.h"
#include "dev_change_callback.h"
#include "driver_pkg_manager.h"
#include "etx_device_mgr.h"
#include "ibus_extension.h"
#include "idev_change_callback.h"
#include "usb_bus_extension.h"
#include "usb_device_info.h"

namespace OHOS {
namespace ExternalDeviceManager {
using namespace std;
using namespace testing::ext;
using namespace OHOS::USB;

const uint32_t ACT_DEVUP = 0;
const uint32_t ACT_DEVDOWN = 1;

class DeviceManagerHotplugMockTest : public testing::Test {
public:
    static void SetUpTestSuite()
    {
        DriverPkgManager::GetInstance().Init();
        ExtDeviceManager::GetInstance().Init();
        // register the bus extension once and keep our own reference so that
        // mocks can be re-injected into it for every case
        g_usbBusExt = make_shared<UsbBusExtension>();
        BusExtensionCore::GetInstance().Register(BusType::BUS_TYPE_USB, g_usbBusExt);
    }

    static void TearDownTestSuite()
    {
        g_usbBusExt = nullptr;
    }

    void SetUp() override
    {
        ASSERT_NE(g_usbBusExt, nullptr);
#ifdef EXTDEVMGR_USB_PASS_THROUGH
        mockUsb = sptr<UsbHostImplMock>(new testing::NiceMock<UsbHostImplMock>());
#else
        mockUsb = sptr<UsbImplMock>(new testing::NiceMock<UsbImplMock>());
#endif
        mockUsbDdk = sptr<UsbDdkServiceMock>(new UsbDdkServiceMock());
        g_usbBusExt->SetUsbInferface(mockUsb);
        g_usbBusExt->SetUsbDdk(mockUsbDdk);
        g_usbBusExt->SetDevChangeCallback(make_shared<DevChangeCallback>());
    }

    void TearDown() override
    {
        // remove whatever this case left over, through public mock events
        USBDeviceInfo info = {ACT_DEVDOWN, BUS_NUM_OK, DEV_ADDR_OK};
        mockUsb->SubscriberDeviceEvent(info);
        info = {ACT_DEVDOWN, BUS_NUM_OK, DEV_ADDR_OK_2};
        mockUsb->SubscriberDeviceEvent(info);
        info = {ACT_DEVDOWN, BUS_NUM_OK_2, DEV_ADDR_OK};
        mockUsb->SubscriberDeviceEvent(info);
        info = {ACT_DEVDOWN, BUS_NUM_OK_2, DEV_ADDR_OK_2};
        mockUsb->SubscriberDeviceEvent(info);
        EXPECT_EQ(DeviceCount(), static_cast<size_t>(0));
        mockUsb = nullptr;
        mockUsbDdk = nullptr;
    }

    // number of registered USB devices, through public query APIs
    static size_t DeviceCount()
    {
        return ExtDeviceManager::GetInstance().QueryDevice(BusType::BUS_TYPE_USB).size();
    }

protected:
#ifdef EXTDEVMGR_USB_PASS_THROUGH
    static sptr<UsbHostImplMock> mockUsb;
#else
    static sptr<UsbImplMock> mockUsb;
#endif
    static sptr<UsbDdkServiceMock> mockUsbDdk;

private:
    static shared_ptr<UsbBusExtension> g_usbBusExt;
};

#ifdef EXTDEVMGR_USB_PASS_THROUGH
sptr<UsbHostImplMock> DeviceManagerHotplugMockTest::mockUsb = nullptr;
#else
sptr<UsbImplMock> DeviceManagerHotplugMockTest::mockUsb = nullptr;
#endif
sptr<UsbDdkServiceMock> DeviceManagerHotplugMockTest::mockUsbDdk = nullptr;
shared_ptr<UsbBusExtension> DeviceManagerHotplugMockTest::g_usbBusExt = nullptr;

HWTEST_F(DeviceManagerHotplugMockTest, HotplugAddRemove001, TestSize.Level1)
{
    USBDeviceInfo info = {ACT_DEVUP, BUS_NUM_OK, DEV_ADDR_OK};

    auto ret = mockUsb->SubscriberDeviceEvent(info);
    EXPECT_EQ(ret, 0);
    EXPECT_EQ(DeviceCount(), static_cast<size_t>(1));

    info.status = ACT_DEVDOWN;
    ret = mockUsb->SubscriberDeviceEvent(info);
    EXPECT_EQ(ret, 0);
    EXPECT_EQ(DeviceCount(), static_cast<size_t>(0));
}

HWTEST_F(DeviceManagerHotplugMockTest, HotplugRepeatAddRemove002, TestSize.Level1)
{
    USBDeviceInfo info = {ACT_DEVUP, BUS_NUM_OK, DEV_ADDR_OK};

    EXPECT_EQ(mockUsb->SubscriberDeviceEvent(info), 0);
    EXPECT_EQ(mockUsb->SubscriberDeviceEvent(info), 0);
    EXPECT_EQ(DeviceCount(), static_cast<size_t>(1));

    info.status = ACT_DEVDOWN;
    EXPECT_EQ(mockUsb->SubscriberDeviceEvent(info), 0);
    EXPECT_EQ(mockUsb->SubscriberDeviceEvent(info), 0);
    EXPECT_EQ(DeviceCount(), static_cast<size_t>(0));
}

HWTEST_F(DeviceManagerHotplugMockTest, HotplugMultiDevice003, TestSize.Level1)
{
    USBDeviceInfo dev1 = {ACT_DEVUP, BUS_NUM_OK, DEV_ADDR_OK};
    USBDeviceInfo dev2 = {ACT_DEVUP, BUS_NUM_OK, DEV_ADDR_OK_2};
    USBDeviceInfo dev3 = {ACT_DEVUP, BUS_NUM_OK_2, DEV_ADDR_OK_2};
    EXPECT_EQ(mockUsb->SubscriberDeviceEvent(dev1), 0);
    EXPECT_EQ(mockUsb->SubscriberDeviceEvent(dev2), 0);
    EXPECT_EQ(mockUsb->SubscriberDeviceEvent(dev3), 0);
    EXPECT_EQ(DeviceCount(), static_cast<size_t>(3));

    dev2.status = ACT_DEVDOWN;
    EXPECT_EQ(mockUsb->SubscriberDeviceEvent(dev2), 0);
    EXPECT_EQ(DeviceCount(), static_cast<size_t>(2));

    dev1.status = ACT_DEVDOWN;
    dev3.status = ACT_DEVDOWN;
    EXPECT_EQ(mockUsb->SubscriberDeviceEvent(dev1), 0);
    EXPECT_EQ(mockUsb->SubscriberDeviceEvent(dev3), 0);
    EXPECT_EQ(DeviceCount(), static_cast<size_t>(0));
}

HWTEST_F(DeviceManagerHotplugMockTest, HotplugMixedBus004, TestSize.Level1)
{
    USBDeviceInfo dev1 = {ACT_DEVUP, BUS_NUM_OK, DEV_ADDR_OK};
    USBDeviceInfo dev2 = {ACT_DEVUP, BUS_NUM_OK_2, DEV_ADDR_OK_2};
    EXPECT_EQ(mockUsb->SubscriberDeviceEvent(dev1), 0);
    EXPECT_EQ(mockUsb->SubscriberDeviceEvent(dev2), 0);
    EXPECT_EQ(DeviceCount(), static_cast<size_t>(2));

    dev1.status = ACT_DEVDOWN;
    USBDeviceInfo dev3 = {ACT_DEVUP, BUS_NUM_OK, DEV_ADDR_OK_2};
    EXPECT_EQ(mockUsb->SubscriberDeviceEvent(dev1), 0);
    EXPECT_EQ(mockUsb->SubscriberDeviceEvent(dev3), 0);
    EXPECT_EQ(DeviceCount(), static_cast<size_t>(2));

    // cleanup: remove the two leftovers of this case
    dev2.status = ACT_DEVDOWN;
    dev3.status = ACT_DEVDOWN;
    EXPECT_EQ(mockUsb->SubscriberDeviceEvent(dev2), 0);
    EXPECT_EQ(mockUsb->SubscriberDeviceEvent(dev3), 0);
    EXPECT_EQ(DeviceCount(), static_cast<size_t>(0));
}

HWTEST_F(DeviceManagerHotplugMockTest, HotplugInvalidDesc005, TestSize.Level1)
{
    USBDeviceInfo info = {ACT_DEVUP, BUS_NUM_OK, DEV_ADDR_OK_ERR_DESC};

    auto ret = mockUsb->SubscriberDeviceEvent(info);
    EXPECT_NE(ret, 0);
    EXPECT_EQ(DeviceCount(), static_cast<size_t>(0));
}

HWTEST_F(DeviceManagerHotplugMockTest, HotplugInvalidDevNum006, TestSize.Level1)
{
    USBDeviceInfo info = {ACT_DEVUP, BUS_NUM_OK, DEV_ADDR_INVALID};

    auto ret = mockUsb->SubscriberDeviceEvent(info);
    EXPECT_NE(ret, 0);
    EXPECT_EQ(DeviceCount(), static_cast<size_t>(0));
}

HWTEST_F(DeviceManagerHotplugMockTest, HotplugRemoveUnknownDev007, TestSize.Level1)
{
    USBDeviceInfo info = {ACT_DEVUP, BUS_NUM_OK, DEV_ADDR_OK};
    EXPECT_EQ(mockUsb->SubscriberDeviceEvent(info), 0);
    EXPECT_EQ(DeviceCount(), static_cast<size_t>(1));

    // removing a device that never existed
    USBDeviceInfo unknown = {ACT_DEVDOWN, BUS_NUM_OK_2, DEV_ADDR_OK};
    auto ret = mockUsb->SubscriberDeviceEvent(unknown);
    EXPECT_EQ(DeviceCount(), static_cast<size_t>(1));

    // cleanup: remove the device added by this case
    info.status = ACT_DEVDOWN;
    EXPECT_EQ(mockUsb->SubscriberDeviceEvent(info), 0);
    EXPECT_EQ(DeviceCount(), static_cast<size_t>(0));
    (void)ret;
}

HWTEST_F(DeviceManagerHotplugMockTest, HotplugQueryDeviceBusType008, TestSize.Level1)
{
    USBDeviceInfo info = {ACT_DEVUP, BUS_NUM_OK, DEV_ADDR_OK};
    EXPECT_EQ(mockUsb->SubscriberDeviceEvent(info), 0);

    auto devices = ExtDeviceManager::GetInstance().QueryDevice(BusType::BUS_TYPE_USB);
    ASSERT_EQ(devices.size(), static_cast<size_t>(1));
    EXPECT_EQ(devices[0]->GetBusType(), BusType::BUS_TYPE_USB);

    info.status = ACT_DEVDOWN;
    EXPECT_EQ(mockUsb->SubscriberDeviceEvent(info), 0);
    EXPECT_EQ(DeviceCount(), static_cast<size_t>(0));
}
} // namespace ExternalDeviceManager
} // namespace OHOS
