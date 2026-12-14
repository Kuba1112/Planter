/**
 * @file factory_data.cpp
 * @brief Implementation of read-only @ref bsp::FactoryDataReader.
 */

#include "factory_data.hpp"
#include <cstring>
#include "crc32_utils.hpp"

namespace bsp {

namespace {

bool isKeyNonTrivial(const uint8_t key[16]) {
    uint8_t or_all = 0u;
    uint8_t and_all = 0xFFu;
    for (size_t i = 0u; i < 16u; ++i) {
        or_all |= key[i];
        and_all &= key[i];
    }
    return (or_all != 0u) && (and_all != 0xFFu);
}

} // namespace

uint32_t FactoryDataReader::computeRecordCrc(const FactoryRecord& rec) {
    return computeCrc32(reinterpret_cast<const uint8_t*>(&rec),
                        sizeof(FactoryRecord) - sizeof(rec.crc32));
}

bool FactoryDataReader::load(FactoryRecord& out) const {
    if (addr_ == 0u) {
        return false;
    }

    constexpr size_t kWords = sizeof(FactoryRecord) / sizeof(uint32_t);
    uint32_t raw_words[kWords];
    const volatile uint32_t* src = reinterpret_cast<const volatile uint32_t*>(addr_);
    for (size_t i = 0u; i < kWords; ++i) {
        raw_words[i] = src[i];
    }

    FactoryRecord cand{};
    std::memcpy(&cand, raw_words, sizeof(cand));

    if ((cand.magic != FactoryRecord::kMagic) ||
        (cand.version != FactoryRecord::kVersion) ||
        (cand.crc32 != computeRecordCrc(cand)) ||
        !isKeyNonTrivial(cand.bthome_bindkey)) {
        return false;
    }

    cand.serial_number[sizeof(cand.serial_number) - 1u] = '\0';
    out = cand;
    return true;
}

} // namespace bsp
