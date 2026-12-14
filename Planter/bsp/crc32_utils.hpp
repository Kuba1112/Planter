/**
 * @file crc32_utils.hpp
 * @brief Shared IEEE 802.3 CRC-32 helper used by both A/B NVM journal and FACTORY partition.
 */

#ifndef PLANTER_BSP_CRC32_UTILS_HPP_
#define PLANTER_BSP_CRC32_UTILS_HPP_

#include <cstddef>
#include <cstdint>

namespace bsp {

/** @brief Compute standard IEEE 802.3 CRC-32 (polynomial 0xEDB88320, matches Python zlib.crc32). */
inline uint32_t computeCrc32(const uint8_t* data, size_t len) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0u; i < len; ++i) {
        crc ^= data[i];
        for (uint8_t bit = 0u; bit < 8u; ++bit) {
            const uint32_t mask = static_cast<uint32_t>(-(static_cast<int32_t>(crc & 1u)));
            crc = (crc >> 1u) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

} // namespace bsp

#endif /* PLANTER_BSP_CRC32_UTILS_HPP_ */
