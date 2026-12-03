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
#include "etx_device_mgr.h"
#include "ext_object.h"
#include "ibus_extension.h"
#include "idev_change_callback.h"
#include "mock_hdi_test_helper.h"
#include "usb_bus_extension.h"
#include "usb_device_info.h"
#include "usb_driver_info.h"

namespace OHOS {
namespace ExternalDeviceManager {
using namespace std;
using namespace testing::ext;
using namespace OHOS::USB;

const uint32_t ACT_DEVUP = 0;
const uint32_t ACT_DEVDOWN = 1;

class UsbMatchMatrixTest : public testing::Test {
public:
    static void SetUpTestSuite()
    {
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
        capture_ = make_shared<CaptureDevChangeCallback>();
        g_usbBusExt->SetDevChangeCallback(capture_);

        // produce the device info through the real mock-event pipeline
        USBDeviceInfo info = {ACT_DEVUP, BUS_NUM_OK, DEV_ADDR_OK};
        ASSERT_EQ(mockUsb->SubscriberDeviceEvent(info), 0);
        ASSERT_NE(capture_->device_, nullptr);
        device_ = static_pointer_cast<UsbDeviceInfo>(capture_->device_);
        ASSERT_NE(device_, nullptr);
        ASSERT_EQ(device_->GetVendorId(), MOCK_DEVICE_VID);
        ASSERT_EQ(device_->GetProductId(), MOCK_DEVICE_PID);
    }

    void TearDown() override
    {
        USBDeviceInfo info = {ACT_DEVDOWN, BUS_NUM_OK, DEV_ADDR_OK};
        if (mockUsb != nullptr) {
            mockUsb->SubscriberDeviceEvent(info);
        }
        mockUsb = nullptr;
        mockUsbDdk = nullptr;
    }

protected:
#ifdef EXTDEVMGR_USB_PASS_THROUGH
    static sptr<UsbHostImplMock> mockUsb;
#else
    static sptr<UsbImplMock> mockUsb;
#endif
    static sptr<UsbDdkServiceMock> mockUsbDdk;
    shared_ptr<CaptureDevChangeCallback> capture_;
    shared_ptr<UsbDeviceInfo> device_;

private:
    static shared_ptr<UsbBusExtension> g_usbBusExt;
};

#ifdef EXTDEVMGR_USB_PASS_THROUGH
sptr<UsbHostImplMock> UsbMatchMatrixTest::mockUsb = nullptr;
#else
sptr<UsbImplMock> UsbMatchMatrixTest::mockUsb = nullptr;
#endif
sptr<UsbDdkServiceMock> UsbMatchMatrixTest::mockUsbDdk = nullptr;
shared_ptr<UsbBusExtension> UsbMatchMatrixTest::g_usbBusExt = nullptr;

// ============================================================================
// ============================================================================

HWTEST_F(UsbMatchMatrixTest, ParseDriverInfoSingleValue001, TestSize.Level1)
{
    auto usbBus = make_shared<UsbBusExtension>();
    ASSERT_NE(usbBus, nullptr);
    map<string, string> metadata = {{"bus", "usb"}, {"pid", "0x1234"}, {"vid", "0x1111"}};
    auto driverInfoExt = usbBus->ParseDriverInfo(metadata);
    ASSERT_NE(driverInfoExt, nullptr);
    auto usbDriverInfo = static_pointer_cast<UsbDriverInfo>(driverInfoExt);
    ASSERT_EQ(usbDriverInfo->GetProductIds().size(), static_cast<size_t>(1));
    ASSERT_EQ(usbDriverInfo->GetVendorIds().size(), static_cast<size_t>(1));
    ASSERT_EQ(usbDriverInfo->GetProductIds()[0], 0x1234);
    ASSERT_EQ(usbDriverInfo->GetVendorIds()[0], 0x1111);
}

HWTEST_F(UsbMatchMatrixTest, ParseDriverInfoMissingPid002, TestSize.Level1)
{
    auto usbBus = make_shared<UsbBusExtension>();
    map<string, string> metadata = {{"bus", "usb"}, {"vid", "0x1111,0x2222"}};
    auto driverInfoExt = usbBus->ParseDriverInfo(metadata);
    ASSERT_NE(driverInfoExt, nullptr);
    auto usbDriverInfo = static_pointer_cast<UsbDriverInfo>(driverInfoExt);
    EXPECT_TRUE(usbDriverInfo->GetProductIds().empty());
    EXPECT_EQ(usbDriverInfo->GetVendorIds().size(), static_cast<size_t>(2));
}

HWTEST_F(UsbMatchMatrixTest, ParseDriverInfoMissingVid003, TestSize.Level1)
{
    auto usbBus = make_shared<UsbBusExtension>();
    map<string, string> metadata = {{"bus", "usb"}, {"pid", "0x1234"}};
    auto driverInfoExt = usbBus->ParseDriverInfo(metadata);
    ASSERT_NE(driverInfoExt, nullptr);
    auto usbDriverInfo = static_pointer_cast<UsbDriverInfo>(driverInfoExt);
    EXPECT_TRUE(usbDriverInfo->GetVendorIds().empty());
    EXPECT_EQ(usbDriverInfo->GetProductIds().size(), static_cast<size_t>(1));
}

HWTEST_F(UsbMatchMatrixTest, ParseDriverInfoEmptyValues004, TestSize.Level1)
{
    auto usbBus = make_shared<UsbBusExtension>();
    map<string, string> metadata = {{"bus", "usb"}, {"pid", ""}, {"vid", ""}};
    auto driverInfoExt = usbBus->ParseDriverInfo(metadata);
    ASSERT_NE(driverInfoExt, nullptr);
    auto usbDriverInfo = static_pointer_cast<UsbDriverInfo>(driverInfoExt);
    EXPECT_TRUE(usbDriverInfo->GetProductIds().empty());
    EXPECT_TRUE(usbDriverInfo->GetVendorIds().empty());
}

HWTEST_F(UsbMatchMatrixTest, ParseDriverInfoEmptyMap005, TestSize.Level1)
{
    auto usbBus = make_shared<UsbBusExtension>();
    map<string, string> metadata = {};
    auto driverInfoExt = usbBus->ParseDriverInfo(metadata);
    ASSERT_NE(driverInfoExt, nullptr);
    auto usbDriverInfo = static_pointer_cast<UsbDriverInfo>(driverInfoExt);
    EXPECT_TRUE(usbDriverInfo->GetProductIds().empty());
    EXPECT_TRUE(usbDriverInfo->GetVendorIds().empty());
}

HWTEST_F(UsbMatchMatrixTest, ParseDriverInfoMixed001, TestSize.Level1)
{
    auto usbBus = make_shared<UsbBusExtension>();
    map<string, string> metadata = {
        {"bus", "usb"}, {"desc", "mock"}, {"vendor", "mockVendor"}, {"pid", "0x5678"}, {"vid", "0x1111,0x2222"}};
    auto driverInfoExt = usbBus->ParseDriverInfo(metadata);
    ASSERT_NE(driverInfoExt, nullptr);
    auto usbDriverInfo = static_pointer_cast<UsbDriverInfo>(driverInfoExt);
    ASSERT_EQ(usbDriverInfo->GetProductIds().size(), static_cast<size_t>(1));
    ASSERT_EQ(usbDriverInfo->GetVendorIds().size(), static_cast<size_t>(2));
    ASSERT_EQ(usbDriverInfo->GetVendorIds()[1], 0x2222);
}

// ============================================================================
//    0x2207=8711, 0x0018=24, 0x1234=4660, 0x5678=22136
// ============================================================================

HWTEST_F(UsbMatchMatrixTest, MatchDriverCrossVidPid001, TestSize.Level1)
{
    auto drvInfo = BuildDriverInfo("usb", "4369,8711", "4660,24");
    ASSERT_NE(drvInfo, nullptr);
    auto usbBus = make_shared<UsbBusExtension>();
    EXPECT_TRUE(usbBus->MatchDriver(*drvInfo, *device_));
}

HWTEST_F(UsbMatchMatrixTest, MatchDriverVidMiss002, TestSize.Level1)
{
    auto drvInfo = BuildDriverInfo("usb", "4369,8738", "24");
    ASSERT_NE(drvInfo, nullptr);
    auto usbBus = make_shared<UsbBusExtension>();
    EXPECT_FALSE(usbBus->MatchDriver(*drvInfo, *device_));
}

HWTEST_F(UsbMatchMatrixTest, MatchDriverPidMiss003, TestSize.Level1)
{
    auto drvInfo = BuildDriverInfo("usb", "8711", "4660,22136");
    ASSERT_NE(drvInfo, nullptr);
    auto usbBus = make_shared<UsbBusExtension>();
    EXPECT_FALSE(usbBus->MatchDriver(*drvInfo, *device_));
}

HWTEST_F(UsbMatchMatrixTest, MatchDriverExtNull004, TestSize.Level1)
{
    auto drvInfo = make_shared<DriverInfo>("mockBundle", "mockDriver");
    ASSERT_EQ(drvInfo->GetInfoExt(), nullptr);
    auto usbBus = make_shared<UsbBusExtension>();
    EXPECT_FALSE(usbBus->MatchDriver(*drvInfo, *device_));
}

HWTEST_F(UsbMatchMatrixTest, MatchDriverLowercaseBus005, TestSize.Level1)
{
    auto drvInfo = BuildDriverInfo("usb", "8711", "24");
    ASSERT_NE(drvInfo, nullptr);
    auto usbBus = make_shared<UsbBusExtension>();
    EXPECT_TRUE(usbBus->MatchDriver(*drvInfo, *device_));
}

HWTEST_F(UsbMatchMatrixTest, MatchDriverMixedCaseBus006, TestSize.Level1)
{
    auto drvInfo = BuildDriverInfo("Usb", "8711", "24");
    ASSERT_NE(drvInfo, nullptr);
    auto usbBus = make_shared<UsbBusExtension>();
    EXPECT_TRUE(usbBus->MatchDriver(*drvInfo, *device_));
}

HWTEST_F(UsbMatchMatrixTest, MatchDriverEmptyVidList007, TestSize.Level1)
{
    auto drvInfo = BuildDriverInfo("usb", "", "24");
    ASSERT_NE(drvInfo, nullptr);
    auto usbBus = make_shared<UsbBusExtension>();
    EXPECT_FALSE(usbBus->MatchDriver(*drvInfo, *device_));
}
} // namespace ExternalDeviceManager
} // namespace OHOS
