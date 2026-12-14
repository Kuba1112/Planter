/**
 * @file fw_info.cpp
 * @brief Instantiates @ref app::kFwHeader in Flash section ".fw_header" from CMake build metadata.
 */

#include "fw_info.hpp"
#include "fw_version_gen.h"

namespace app {

#if defined(__arm__)
__attribute__((section(".fw_header"), used))
#endif
const FwHeader kFwHeader = {
    FwHeader::kMagic,
    FwHeader::kHeaderVersion,
    static_cast<uint16_t>(PLANTER_HW_REVISION),
    static_cast<uint8_t>(PLANTER_FW_VERSION_MAJOR),
    static_cast<uint8_t>(PLANTER_FW_VERSION_MINOR),
    static_cast<uint8_t>(PLANTER_FW_VERSION_PATCH),
    static_cast<uint8_t>(PLANTER_FW_GIT_DIRTY),
    PLANTER_FW_GIT_SHA,
    PLANTER_FW_VERSION_STR,
    "PlanterF103"
};

} // namespace app
