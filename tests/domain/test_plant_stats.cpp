#include <gtest/gtest.h>

#include <cstring>

#include "mutex.hpp"
#include "plant_profile.hpp"
#include "plant_stats.hpp"

namespace {

class PlantStatsTest : public ::testing::Test {
protected:
    void SetUp() override {
        ASSERT_TRUE(mutex_.init());
    }

    rtos::Mutex mutex_{};
    domain::PlantStatsTracker tracker_{mutex_};
};

TEST_F(PlantStatsTest, NotReadyBeforeFirstDayCycleCompletes) {
    tracker_.recordSample(1u, 2400, 65u, 2000u);
    const domain::PlantEvaluation eval = tracker_.evaluateLastDay(1u);
    EXPECT_FALSE(eval.ready);
}

TEST_F(PlantStatsTest, EvaluatesOptimalConditionsForMonstera) {
    // Monstera (index 1): light 1000..4000 lx for >= 10h (60 samples),
    // day temp 20..30 C, night temp 18..22 C, humidity 60..80%
    for (int i = 0; i < 65; ++i) {
        tracker_.recordSample(1u, 2500, 70u, 2500u); // daytime, good light
    }
    for (int i = 0; i < 40; ++i) {
        tracker_.recordSample(1u, 2000, 65u, 2u); // nighttime (< 5 lx)
    }
    tracker_.finishDayCycle();

    const domain::PlantEvaluation eval = tracker_.evaluateLastDay(1u);
    ASSERT_TRUE(eval.ready);
    EXPECT_STREQ(eval.light_status, "All good!");
    EXPECT_STREQ(eval.temp_status, "All good!");
    EXPECT_STREQ(eval.hum_status, "All good!");
}

TEST_F(PlantStatsTest, DetectsTooBrightTooHotAndTooDry) {
    // >= 12 samples above light_max_lx (4000) -> "Too bright!"
    for (int i = 0; i < 15; ++i) {
        tracker_.recordSample(1u, 3300, 40u, 8000u);
    }
    tracker_.finishDayCycle();

    const domain::PlantEvaluation eval = tracker_.evaluateLastDay(1u);
    ASSERT_TRUE(eval.ready);
    EXPECT_STREQ(eval.light_status, "Too bright!");
    EXPECT_STREQ(eval.temp_status, "Too hot(D)");
    EXPECT_STREQ(eval.hum_status, "Too dry!");
}

TEST_F(PlantStatsTest, DetectsNightColdAndWetHumidityWithHysteresis) {
    // Start in daytime (> 15 lx)
    tracker_.recordSample(1u, 2400, 90u, 2000u);
    // Intermediate 10 lx keeps daytime due to 5..15 lx hysteresis
    tracker_.recordSample(1u, 2400, 90u, 10u);
    // Drop below 5 lx transitions to nighttime
    tracker_.recordSample(1u, 1500, 90u, 2u);
    // Intermediate 10 lx stays nighttime
    tracker_.recordSample(1u, 1500, 90u, 10u);
    tracker_.finishDayCycle();

    const domain::PlantEvaluation eval = tracker_.evaluateLastDay(1u);
    ASSERT_TRUE(eval.ready);
    EXPECT_STREQ(eval.light_status, "Too dark!");
    EXPECT_STREQ(eval.temp_status, "Too cold(N)");
    EXPECT_STREQ(eval.hum_status, "Too wet!");
}

TEST_F(PlantStatsTest, IgnoresOutOfRangeSensorReadings) {
    tracker_.recordSample(1u, -2500, 50u, 150000u); // temp too low, lux > 100k
    tracker_.recordSample(1u, 7500, 101u, 150000u); // temp too high, hum > 100
    tracker_.finishDayCycle();

    const domain::PlantEvaluation eval = tracker_.evaluateLastDay(1u);
    ASSERT_TRUE(eval.ready);
    EXPECT_STREQ(eval.temp_status, "No data");
    EXPECT_STREQ(eval.hum_status, "No data");
}

TEST_F(PlantStatsTest, OutOfBoundsPlantIndexFallsBackToProfileZero) {
    EXPECT_STREQ(domain::plantProfileAt(0u).name, "Poinsettia");
    EXPECT_STREQ(domain::plantProfileAt(99u).name, "Poinsettia");
}

} // namespace
