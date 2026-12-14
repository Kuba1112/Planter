/**
 * @file fw_info.hpp
 * @brief Fixed-offset firmware metadata header (.fw_header) for traceability and binary inspection.
 */

#ifndef PLANTER_APP_FW_INFO_HPP_
#define PLANTER_APP_FW_INFO_HPP_

#include <cstdint>

namespace app {

/**
 * @brief 64-byte firmware metadata header placed in dedicated Flash section ".fw_header"
 *        immediately after .isr_vector so external tools and bootloaders can inspect .bin files.
 */
struct FwHeader {
    static constexpr uint32_t kMagic         = 0x504C4657u; /* "PLFW" */
    static constexpr uint16_t kHeaderVersion = 1u;

    uint32_t magic;
    uint16_t header_version;
    uint16_t hw_revision;
    uint8_t  major;
    uint8_t  minor;
    uint8_t  patch;
    uint8_t  dirty;
    char     git_sha[12];
    char     version_str[24];
    char     product[16];
};

static_assert(sizeof(FwHeader) == 64u, "FwHeader must remain exactly 64 bytes");

/** @brief Global constant firmware header embedded in Flash section ".fw_header". */
extern const FwHeader kFwHeader;

} // namespace app

#endif /* PLANTER_APP_FW_INFO_HPP_ */
