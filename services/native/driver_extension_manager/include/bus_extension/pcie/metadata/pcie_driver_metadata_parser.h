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

#ifndef OHOS_EDM_PCIE_DRIVER_METADATA_PARSER_H
#define OHOS_EDM_PCIE_DRIVER_METADATA_PARSER_H

#include "bus_extension/pcie/common/pcie_driver_types.h"
#include <functional>
#include <string>

namespace OHOS {
namespace ExternalDeviceManager {

class PcieDriverMetadataParser {
public:
    // Optional reader for injecting ELF bytes in tests.
    using FileReader = std::function<bool(const std::string& driverPath,
                                           std::string& content)>;

    // Reads only the required ELF sections by default.
    PcieDriverMetadataParser() = default;
    // Uses the supplied reader instead of opening the driver file.
    explicit PcieDriverMetadataParser(FileReader fileReader);
    ~PcieDriverMetadataParser() = default;

    PcieDriverMetadataResult Parse(const PcieDriverRecord& driver);

private:
    PcieDriverFailureReason ReadModinfo(const std::string &driverPath, std::string &modinfoContent);
    bool SplitModinfo(const std::string &modinfoContent, PcieDriverMetadata &metadata);
    bool TryParseLine(const std::string& modinfoEntry, PcieDriverMetadata& metadata);
    PcieDriverMetadataResult BuildSuccess(const PcieDriverRecord& driver,
                                       const PcieDriverMetadata& metadata);
    PcieDriverMetadataResult BuildFailure(const PcieDriverRecord& driver,
                                       PcieDriverFailureReason reason,
                                       const PcieDriverMetadata& partialMetadata);

    // Reader used by Parse when injection is enabled.
    FileReader fileReader_;
    // Tracks injection even when the supplied reader is empty.
    bool useInjectedFileReader_ = false;
};

} // namespace ExternalDeviceManager
} // namespace OHOS
#endif
