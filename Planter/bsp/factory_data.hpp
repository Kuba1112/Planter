/**
 * @file factory_data.hpp
 * @brief Read-only reader for the write-once 1 KB FACTORY Flash partition (0x0800F400).
 *
 * Provisioned once on the manufacturing line by tools/provision.py. Firmware never erases
 * or writes this page so firmware updates and NVM resets never wipe device identity/keys.
 */

#ifndef PLANTER_BSP_FACTORY_DATA_HPP_
#define PLANTER_BSP_FACTORY_DATA_HPP_

#include <cstddef>
#include <cstdint>

namespace bsp {

/**
 * @brief Fixed 64-byte factory provisioning record stored at the start of the FACTORY page.
 *        Binary layout matches tools/provision.py (little-endian struct "<IHH16s16s6s14sI").
 */
struct FactoryRecord {
    static constexpr uint32_t kMagic   = 0x504C4643u; /* "PLFC" */
    static constexpr uint16_t kVersion = 1u;

    uint32_t magic;
    uint16_t version;
    uint16_t hw_revision;
    char     serial_number[16];   /**< NUL-terminated unit serial, e.g. "PLT-2026-000001". */
    uint8_t  bthome_bindkey[16];  /**< Unique per-device 128-bit AES-CCM bindkey. */
    uint8_t  device_mac[6];       /**< Optional static random MAC (all-zero = use nRF FICR). */
    uint8_t  reserved[14];        /**< 0xFF-padded space reserved for future factory cal. */
    uint32_t crc32;               /**< IEEE 802.3 CRC-32 over the preceding 60 bytes. */
};

static_assert(sizeof(FactoryRecord) == 64u, "FactoryRecord must remain exactly 64 bytes");

/**
 * @brief Read-only validator for the FACTORY Flash partition (no write/erase capability).
 */
class FactoryDataReader {
public:
    static constexpr std::uintptr_t kDefaultAddress = 0x0800F400u;

    explicit FactoryDataReader(std::uintptr_t address = kDefaultAddress) : addr_(address) {}

    /**
     * @brief Read and validate the factory record (magic, version, non-trivial key, CRC-32).
     * @param out Receives validated record (with guaranteed NUL-terminated serial_number).
     * @return true if the FACTORY partition contains a valid provisioned record.
     */
    bool load(FactoryRecord& out) const;

    /** @brief Compute expected IEEE CRC-32 for a @ref FactoryRecord (used by tests/tools). */
    static uint32_t computeRecordCrc(const FactoryRecord& rec);

private:
    std::uintptr_t addr_;
};

} // namespace bsp

#endif /* PLANTER_BSP_FACTORY_DATA_HPP_ */
