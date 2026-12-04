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
#include <cstdint>
#include <string>
#include <vector>

#include "bus_extension/pcie/metadata/pcie_driver_metadata_parser.h"

namespace OHOS {
namespace ExternalDeviceManager {
using namespace std;
using namespace testing::ext;

namespace {

// ELF format constants used when synthesizing a minimal test kernel module.
constexpr int BITS_PER_BYTE = 8;
constexpr int BYTES_PER_UINT32 = 4;
constexpr int BYTES_PER_UINT64 = 8;
constexpr uint8_t ELF_MAGIC_FIRST_BYTE = 0x7f;
constexpr uint8_t ELF_CLASS_64 = 2;
constexpr uint8_t ELF_DATA_LITTLE_ENDIAN = 1;
constexpr uint8_t ELF_VERSION_CURRENT = 1;
constexpr int ELF_IDENT_PADDING_BYTES = 9;
constexpr uint16_t ELF_TYPE_RELOCATABLE = 1;
constexpr uint32_t SECTION_TYPE_NULL = 0;
constexpr uint32_t SECTION_TYPE_PROGBITS = 1;
constexpr uint32_t SECTION_TYPE_STRTAB = 3;
constexpr uint32_t SECTION_ALIGN_ONE = 1;
constexpr uint32_t MODINFO_NAME_OFFSET = 1;
constexpr uint32_t SHSTRTAB_NAME_OFFSET = 10;

void AppendU8(std::string &buffer, uint8_t value)
{
    buffer.push_back(static_cast<char>(value));
}

void AppendU16(std::string &buffer, uint16_t value)
{
    buffer.push_back(static_cast<char>(value & 0xff));
    buffer.push_back(static_cast<char>((value >> BITS_PER_BYTE) & 0xff));
}

void AppendU32(std::string &buffer, uint32_t value)
{
    for (int i = 0; i < BYTES_PER_UINT32; ++i) {
        buffer.push_back(static_cast<char>((value >> (BITS_PER_BYTE * i)) & 0xff));
    }
}

void AppendU64(std::string &buffer, uint64_t value)
{
    for (int i = 0; i < BYTES_PER_UINT64; ++i) {
        buffer.push_back(static_cast<char>((value >> (BITS_PER_BYTE * i)) & 0xff));
    }
}

void AppendSectionHeader(std::string &buffer, uint32_t name, uint32_t type, uint64_t offset, uint64_t size)
{
    AppendU32(buffer, name);
    AppendU32(buffer, type);
    AppendU64(buffer, 0);         // sh_flags
    AppendU64(buffer, 0);         // sh_addr
    AppendU64(buffer, offset);    // sh_offset
    AppendU64(buffer, size);      // sh_size
    AppendU32(buffer, 0);         // sh_link
    AppendU32(buffer, 0);         // sh_info
    AppendU64(buffer, SECTION_ALIGN_ONE); // sh_addralign
    AppendU64(buffer, 0);         // sh_entsize
}

// Build a minimal 64-bit little-endian ELF carrying a single .modinfo section.
std::string BuildTestKernelModule(const std::string &modinfo)
{
    constexpr size_t ELF_HEADER_SIZE = 64;
    constexpr size_t SECTION_HEADER_SIZE = 64;
    constexpr uint16_t SECTION_COUNT = 3;
    constexpr uint16_t SHSTRTAB_INDEX = 2;
    const std::string sectionNameTable("\0.modinfo\0.shstrtab\0", 20);
    const uint64_t modinfoOffset = ELF_HEADER_SIZE + SECTION_HEADER_SIZE * SECTION_COUNT;
    const uint64_t sectionNameTableOffset = modinfoOffset + modinfo.size();

    std::string elf;
    elf.reserve(sectionNameTableOffset + sectionNameTable.size());

    AppendU8(elf, ELF_MAGIC_FIRST_BYTE);
    AppendU8(elf, 'E');
    AppendU8(elf, 'L');
    AppendU8(elf, 'F');
    AppendU8(elf, ELF_CLASS_64);                    // EI_CLASS
    AppendU8(elf, ELF_DATA_LITTLE_ENDIAN);          // EI_DATA
    AppendU8(elf, ELF_VERSION_CURRENT);             // EI_VERSION
    for (int i = 0; i < ELF_IDENT_PADDING_BYTES; ++i) {
        AppendU8(elf, 0);
    }
    AppendU16(elf, ELF_TYPE_RELOCATABLE);           // e_type
    AppendU16(elf, 0);                              // e_machine
    AppendU32(elf, ELF_VERSION_CURRENT);            // e_version
    AppendU64(elf, 0);                              // e_entry
    AppendU64(elf, 0);                              // e_phoff
    AppendU64(elf, ELF_HEADER_SIZE);                // e_shoff
    AppendU32(elf, 0);                              // e_flags
    AppendU16(elf, ELF_HEADER_SIZE);                // e_ehsize
    AppendU16(elf, 0);                              // e_phentsize
    AppendU16(elf, 0);                              // e_phnum
    AppendU16(elf, SECTION_HEADER_SIZE);            // e_shentsize
    AppendU16(elf, SECTION_COUNT);                  // e_shnum
    AppendU16(elf, SHSTRTAB_INDEX);                 // e_shstrndx

    AppendSectionHeader(elf, 0, SECTION_TYPE_NULL, 0, 0);
    AppendSectionHeader(elf, MODINFO_NAME_OFFSET, SECTION_TYPE_PROGBITS, modinfoOffset, modinfo.size());
    AppendSectionHeader(elf, SHSTRTAB_NAME_OFFSET, SECTION_TYPE_STRTAB,
        sectionNameTableOffset, sectionNameTable.size());

    elf.append(modinfo);
    elf.append(sectionNameTable);
    return elf;
}

PcieDriverMetadataParser::FileReader ReaderFor(const std::string &content)
{
    return [content](const std::string &, std::string &out) {
        out = content;
        return true;
    };
}

// Builds the .modinfo content with explicit '\0' separators so embedded null
// bytes are preserved (string literals would be truncated at the first '\0').
std::string BuildModinfo(const std::vector<std::string> &entries)
{
    std::string modinfo;
    for (const auto &entry : entries) {
        modinfo.append(entry);
        modinfo.push_back('\0');
    }
    return modinfo;
}

} // namespace

class PcieDriverMetadataParserTest : public testing::Test {
public:
    void SetUp() override {}
    void TearDown() override {}
};

HWTEST_F(PcieDriverMetadataParserTest, ParseInvalidRecordTest, TestSize.Level1)
{
    PcieDriverMetadataParser parser(ReaderFor(""));
    PcieDriverRecord driver;
    driver.isValid = false;

    auto result = parser.Parse(driver);
    EXPECT_FALSE(result.parseSucceeded);
    EXPECT_EQ(result.failReason, PcieDriverFailureReason::INVALID_RECORD);
}

HWTEST_F(PcieDriverMetadataParserTest, ParseFileNotReadableTest, TestSize.Level1)
{
    PcieDriverMetadataParser parser([](const std::string &, std::string &) { return false; });
    PcieDriverRecord driver;
    driver.isValid = true;
    driver.driverPath = "/sandbox/driver.ko";

    auto result = parser.Parse(driver);
    EXPECT_FALSE(result.parseSucceeded);
    EXPECT_EQ(result.failReason, PcieDriverFailureReason::FILE_NOT_READABLE);
}

HWTEST_F(PcieDriverMetadataParserTest, ParseUnsupportedFormatTest, TestSize.Level1)
{
    PcieDriverMetadataParser parser(ReaderFor("not an elf file"));
    PcieDriverRecord driver;
    driver.isValid = true;
    driver.driverPath = "/sandbox/driver.ko";

    auto result = parser.Parse(driver);
    EXPECT_FALSE(result.parseSucceeded);
    EXPECT_EQ(result.failReason, PcieDriverFailureReason::UNSUPPORTED_FORMAT);
}

HWTEST_F(PcieDriverMetadataParserTest, ParseNoKabiOrVermagicTest, TestSize.Level1)
{
    std::string elf = BuildTestKernelModule(BuildModinfo({"alias=pci:v000010ECd00008168*"}));
    PcieDriverMetadataParser parser(ReaderFor(elf));
    PcieDriverRecord driver;
    driver.isValid = true;
    driver.driverPath = "/sandbox/driver.ko";

    auto result = parser.Parse(driver);
    EXPECT_FALSE(result.parseSucceeded);
    EXPECT_EQ(result.failReason, PcieDriverFailureReason::NO_DRIVER_KABI_METADATA);
}

HWTEST_F(PcieDriverMetadataParserTest, ParseSuccessTest, TestSize.Level1)
{
    std::string elf = BuildTestKernelModule(
        BuildModinfo({"alias=pci:v000010ECd00008168*", "vermagic=6.6.127-oh"}));
    PcieDriverMetadataParser parser(ReaderFor(elf));
    PcieDriverRecord driver;
    driver.isValid = true;
    driver.driverPath = "/sandbox/driver.ko";

    auto result = parser.Parse(driver);
    EXPECT_TRUE(result.parseSucceeded);
    EXPECT_EQ(result.failReason, PcieDriverFailureReason::NONE);
    EXPECT_TRUE(result.metadata.isParseable);
    EXPECT_EQ(result.metadata.vermagic, "6.6.127-oh");
    EXPECT_EQ(result.metadata.driverPath, "/sandbox/driver.ko");
    ASSERT_EQ(result.metadata.aliases.size(), 1u);
    EXPECT_EQ(result.metadata.aliases[0], "pci:v000010ECd00008168*");
}

} // namespace ExternalDeviceManager
} // namespace OHOS