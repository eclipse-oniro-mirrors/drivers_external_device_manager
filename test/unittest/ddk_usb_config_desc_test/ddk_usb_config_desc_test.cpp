/*
 * Copyright (c) 2023-2026 Huawei Device Co., Ltd.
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
#include <cstdint>
#include <vector>
#include "usb_config_desc_parser.h"

using namespace testing::ext;
using namespace OHOS::ExternalDeviceManager;

namespace {
constexpr uint8_t DESC_TYPE_CONFIG = 0x02;
constexpr uint8_t DESC_TYPE_INVALID = 0x03;
constexpr uint8_t DESC_TYPE_INTERFACE = 0x04;
constexpr size_t CONFIG_DESC_SIZE = 9;
constexpr size_t INTERFACE_DESC_SIZE = 9;
constexpr int32_t USB_MAXALTSETTING = 128;
constexpr int UINT16_HIGH_BYTE_SHIFT = 8;

void AppendConfigDescriptor(std::vector<uint8_t> &buffer, uint8_t numInterfaces, uint16_t totalLength)
{
    buffer.push_back(static_cast<uint8_t>(CONFIG_DESC_SIZE));
    buffer.push_back(DESC_TYPE_CONFIG);
    buffer.push_back(static_cast<uint8_t>(totalLength & 0xFF));
    buffer.push_back(static_cast<uint8_t>(totalLength >> UINT16_HIGH_BYTE_SHIFT));
    buffer.push_back(numInterfaces);
    buffer.push_back(0x01); // bConfigurationValue
    buffer.push_back(0x00); // iConfiguration
    buffer.push_back(0x80); // bmAttributes
    buffer.push_back(0x32); // bMaxPower
}

void AppendInterfaceDescriptor(std::vector<uint8_t> &buffer, uint8_t interfaceNumber, uint8_t altSetting)
{
    buffer.push_back(static_cast<uint8_t>(INTERFACE_DESC_SIZE));
    buffer.push_back(DESC_TYPE_INTERFACE);
    buffer.push_back(interfaceNumber);
    buffer.push_back(altSetting);
    buffer.push_back(0x00); // bNumEndpoints
    buffer.push_back(0xFF); // bInterfaceClass
    buffer.push_back(0xFF); // bInterfaceSubClass
    buffer.push_back(0xFF); // bInterfaceProtocol
    buffer.push_back(0x00); // iInterface
}

std::vector<uint8_t> BuildSameInterfaceBuffer(int32_t interfaceDescCount)
{
    std::vector<uint8_t> buffer;
    AppendConfigDescriptor(buffer, 1,
        static_cast<uint16_t>(CONFIG_DESC_SIZE + interfaceDescCount * INTERFACE_DESC_SIZE));
    for (int32_t i = 0; i < interfaceDescCount; ++i) {
        AppendInterfaceDescriptor(buffer, 0, static_cast<uint8_t>(i));
    }
    return buffer;
}
} // namespace

class UsbConfigDescParserTest : public testing::Test {
};

HWTEST_F(UsbConfigDescParserTest, ParseValidConfigDescriptorTest, TestSize.Level1)
{
    std::vector<uint8_t> buffer;
    AppendConfigDescriptor(buffer, 1, static_cast<uint16_t>(CONFIG_DESC_SIZE + INTERFACE_DESC_SIZE));
    AppendInterfaceDescriptor(buffer, 0, 0);

    UsbDdkConfigDescriptor *config = nullptr;
    ASSERT_EQ(ParseUsbConfigDescriptor(buffer, &config), USB_DDK_SUCCESS);
    ASSERT_NE(config, nullptr);
    EXPECT_EQ(config->configDescriptor.bDescriptorType, DESC_TYPE_CONFIG);
    EXPECT_EQ(config->configDescriptor.wTotalLength, CONFIG_DESC_SIZE + INTERFACE_DESC_SIZE);
    EXPECT_EQ(config->configDescriptor.bNumInterfaces, 1);
    ASSERT_NE(config->interface, nullptr);
    EXPECT_EQ(config->interface[0].numAltsetting, 1);
    FreeUsbConfigDescriptor(config);
}

HWTEST_F(UsbConfigDescParserTest, ParseMultiInterfaceAltsettingTest, TestSize.Level1)
{
    std::vector<uint8_t> buffer;
    AppendConfigDescriptor(buffer, 2, static_cast<uint16_t>(CONFIG_DESC_SIZE + 3 * INTERFACE_DESC_SIZE));
    AppendInterfaceDescriptor(buffer, 0, 0);
    AppendInterfaceDescriptor(buffer, 0, 1);
    AppendInterfaceDescriptor(buffer, 1, 0);

    UsbDdkConfigDescriptor *config = nullptr;
    ASSERT_EQ(ParseUsbConfigDescriptor(buffer, &config), USB_DDK_SUCCESS);
    ASSERT_NE(config, nullptr);
    EXPECT_EQ(config->configDescriptor.bNumInterfaces, 2);
    ASSERT_NE(config->interface, nullptr);
    EXPECT_EQ(config->interface[0].numAltsetting, 2);
    EXPECT_EQ(config->interface[0].altsetting[1].interfaceDescriptor.bAlternateSetting, 1);
    EXPECT_EQ(config->interface[1].numAltsetting, 1);
    FreeUsbConfigDescriptor(config);
}

HWTEST_F(UsbConfigDescParserTest, AltsettingExceedsLimitTest, TestSize.Level1)
{
    std::vector<uint8_t> buffer = BuildSameInterfaceBuffer(USB_MAXALTSETTING + 1);

    UsbDdkConfigDescriptor *config = nullptr;
    ASSERT_EQ(ParseUsbConfigDescriptor(buffer, &config), USB_DDK_INVALID_OPERATION);
}

HWTEST_F(UsbConfigDescParserTest, AltsettingAtLimitTest, TestSize.Level1)
{
    std::vector<uint8_t> buffer = BuildSameInterfaceBuffer(USB_MAXALTSETTING);

    UsbDdkConfigDescriptor *config = nullptr;
    ASSERT_EQ(ParseUsbConfigDescriptor(buffer, &config), USB_DDK_SUCCESS);
    ASSERT_NE(config, nullptr);
    ASSERT_NE(config->interface, nullptr);
    EXPECT_EQ(config->interface[0].numAltsetting, USB_MAXALTSETTING);
    FreeUsbConfigDescriptor(config);
}

HWTEST_F(UsbConfigDescParserTest, ZeroLengthExtraDescriptorTest, TestSize.Level1)
{
    std::vector<uint8_t> buffer;
    buffer.reserve(CONFIG_DESC_SIZE + INTERFACE_DESC_SIZE + 6);
    AppendConfigDescriptor(buffer, 1, static_cast<uint16_t>(CONFIG_DESC_SIZE + INTERFACE_DESC_SIZE + 6));
    AppendInterfaceDescriptor(buffer, 0, 0);
    buffer.insert(buffer.end(), {0x00, DESC_TYPE_INVALID, 0x01, 0x02, 0x03, 0x04});

    UsbDdkConfigDescriptor *config = nullptr;
    ASSERT_EQ(ParseUsbConfigDescriptor(buffer, &config), USB_DDK_INVALID_PARAMETER);
}

HWTEST_F(UsbConfigDescParserTest, OversizedLengthExtraDescriptorTest, TestSize.Level1)
{
    std::vector<uint8_t> buffer;
    buffer.reserve(CONFIG_DESC_SIZE + INTERFACE_DESC_SIZE + 4);
    AppendConfigDescriptor(buffer, 1, static_cast<uint16_t>(CONFIG_DESC_SIZE + INTERFACE_DESC_SIZE + 4));
    AppendInterfaceDescriptor(buffer, 0, 0);
    buffer.insert(buffer.end(), {0x0A, DESC_TYPE_INVALID, 0x01, 0x02});

    UsbDdkConfigDescriptor *config = nullptr;
    ASSERT_EQ(ParseUsbConfigDescriptor(buffer, &config), USB_DDK_INVALID_PARAMETER);
}
