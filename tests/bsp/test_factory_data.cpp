#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <cstring>

#include "factory_data.hpp"

namespace {

bsp::FactoryRecord makeValidRecord() {
    bsp::FactoryRecord rec{};
    rec.magic = bsp::FactoryRecord::kMagic;
    rec.version = bsp::FactoryRecord::kVersion;
    rec.hw_revision = 2u;
    static constexpr char kSerial[16] = "PLT-2026-000042";
    std::memcpy(rec.serial_number, kSerial, sizeof(rec.serial_number));
    for (size_t i = 0u; i < 16u; ++i) {
        rec.bthome_bindkey[i] = static_cast<uint8_t>(0x10u + i);
    }
    const uint8_t mac[6] = {0xD4u, 0x11u, 0x22u, 0x33u, 0x44u, 0x55u};
    std::memcpy(rec.device_mac, mac, sizeof(mac));
    std::memset(rec.reserved, 0xFF, sizeof(rec.reserved));
    rec.crc32 = bsp::FactoryDataReader::computeRecordCrc(rec);
    return rec;
}

TEST(FactoryDataTest, LoadsValidRecordWithMatchingCrc32) {
    alignas(4) bsp::FactoryRecord image = makeValidRecord();
    bsp::FactoryDataReader reader(reinterpret_cast<std::uintptr_t>(&image));

    bsp::FactoryRecord loaded{};
    ASSERT_TRUE(reader.load(loaded));
    EXPECT_EQ(loaded.hw_revision, 2u);
    EXPECT_STREQ(loaded.serial_number, "PLT-2026-000042");
    EXPECT_EQ(loaded.bthome_bindkey[0], 0x10u);
    EXPECT_EQ(loaded.bthome_bindkey[15], 0x1Fu);
    EXPECT_EQ(loaded.device_mac[0], 0xD4u);
    EXPECT_EQ(loaded.device_mac[5], 0x55u);
    /* Exact CRC-32 parity with tools/provision.py (zlib.crc32 over the 60-byte header body) */
    EXPECT_EQ(loaded.crc32, 0x4F2960B2u);
}

TEST(FactoryDataTest, RejectsErasedFlashPageAndNullAddress) {
    alignas(4) std::array<uint8_t, sizeof(bsp::FactoryRecord)> erased{};
    erased.fill(0xFFu);

    bsp::FactoryDataReader reader(reinterpret_cast<std::uintptr_t>(erased.data()));
    bsp::FactoryRecord out{};
    EXPECT_FALSE(reader.load(out));

    bsp::FactoryDataReader null_reader(0u);
    EXPECT_FALSE(null_reader.load(out));
}

TEST(FactoryDataTest, RejectsCorruptedByteOrInvalidVersion) {
    alignas(4) bsp::FactoryRecord image = makeValidRecord();
    bsp::FactoryDataReader reader(reinterpret_cast<std::uintptr_t>(&image));
    bsp::FactoryRecord out{};

    // Flip 1 bit in bindkey -> CRC mismatch
    image.bthome_bindkey[7] ^= 0x01u;
    EXPECT_FALSE(reader.load(out));

    // Restore key, bump version with valid CRC -> version mismatch
    image.bthome_bindkey[7] ^= 0x01u;
    image.version = 2u;
    image.crc32 = bsp::FactoryDataReader::computeRecordCrc(image);
    EXPECT_FALSE(reader.load(out));
}

TEST(FactoryDataTest, RejectsAllZeroOrAllFfBindkeyEvenWithValidCrc) {
    alignas(4) bsp::FactoryRecord image = makeValidRecord();
    bsp::FactoryDataReader reader(reinterpret_cast<std::uintptr_t>(&image));
    bsp::FactoryRecord out{};

    std::memset(image.bthome_bindkey, 0x00, sizeof(image.bthome_bindkey));
    image.crc32 = bsp::FactoryDataReader::computeRecordCrc(image);
    EXPECT_FALSE(reader.load(out));

    std::memset(image.bthome_bindkey, 0xFF, sizeof(image.bthome_bindkey));
    image.crc32 = bsp::FactoryDataReader::computeRecordCrc(image);
    EXPECT_FALSE(reader.load(out));
}

} // namespace
