#include <gtest/gtest.h>

#include "mutex.hpp"
#include "telemetry_store.hpp"

namespace {

TEST(TelemetryStoreTest, UpdatesEachDomainFieldIndependently) {
    rtos::Mutex mutex;
    ASSERT_TRUE(mutex.init());
    domain::TelemetryStore store(mutex);

    store.updateAir(2345, 58u);
    store.updateLight(12345u);
    store.updateSoil(2100u, 64u);
    store.updateBattery(395u, 72u);

    const domain::TelemetrySnapshot snap = store.snapshot();
    EXPECT_TRUE(snap.air_valid);
    EXPECT_TRUE(snap.light_valid);
    EXPECT_TRUE(snap.soil_valid);
    EXPECT_TRUE(snap.battery_valid);
    EXPECT_EQ(snap.temp_c_x100, 2345);
    EXPECT_EQ(snap.air_hum_pct, 58u);
    EXPECT_EQ(snap.light_lux, 12345u);
    EXPECT_EQ(snap.soil_raw, 2100u);
    EXPECT_EQ(snap.soil_hum_pct, 64u);
    EXPECT_EQ(snap.battery_centi_v, 395u);
    EXPECT_EQ(snap.battery_pct, 72u);

    // Invalidating air/light clears only their validity flags
    store.invalidateAir();
    store.invalidateLight();
    const domain::TelemetrySnapshot snap_inv = store.snapshot();
    EXPECT_FALSE(snap_inv.air_valid);
    EXPECT_FALSE(snap_inv.light_valid);
    EXPECT_TRUE(snap_inv.soil_valid);
    EXPECT_TRUE(snap_inv.battery_valid);

    // Partial update preserves all other fields and re-validates air
    store.updateAir(-125, 99u);
    const domain::TelemetrySnapshot snap2 = store.snapshot();
    EXPECT_TRUE(snap2.air_valid);
    EXPECT_FALSE(snap2.light_valid);
    EXPECT_EQ(snap2.temp_c_x100, -125);
    EXPECT_EQ(snap2.air_hum_pct, 99u);
    EXPECT_EQ(snap2.light_lux, 12345u);
    EXPECT_EQ(snap2.soil_hum_pct, 64u);
    EXPECT_EQ(snap2.battery_pct, 72u);
}

} // namespace
