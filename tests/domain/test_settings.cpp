#include <gtest/gtest.h>
#include <gmock/gmock.h>

#include "mocks/bsp_mocks.hpp"
#include "mutex.hpp"
#include "plant_profile.hpp"
#include "settings.hpp"

namespace {

using ::testing::_;
using ::testing::DoAll;
using ::testing::Return;
using ::testing::SaveArg;
using ::testing::SetArgReferee;

TEST(UserSettingsTest, RawToMoisturePercentLinearInterpolationAndClamping) {
    domain::UserSettings cfg{};
    cfg.calib_min = 1000u; // wet -> 100%
    cfg.calib_max = 3000u; // dry -> 0%

    EXPECT_EQ(cfg.rawToMoisturePercent(900u), 100u);
    EXPECT_EQ(cfg.rawToMoisturePercent(1000u), 100u);
    EXPECT_EQ(cfg.rawToMoisturePercent(2000u), 50u);
    EXPECT_EQ(cfg.rawToMoisturePercent(2500u), 25u);
    EXPECT_EQ(cfg.rawToMoisturePercent(3000u), 0u);
    EXPECT_EQ(cfg.rawToMoisturePercent(4095u), 0u);
}

TEST(UserSettingsTest, WateringPointRawInverseMapping) {
    domain::UserSettings cfg{};
    cfg.calib_min = 1000u;
    cfg.calib_max = 3000u;
    cfg.watering_point = 30u; // 30% moisture -> 3000 - 0.3 * 2000 = 2400

    EXPECT_EQ(cfg.wateringPointRaw(), 2400u);
}

TEST(UserSettingsTest, SanitizeCalibrationSwapsInvertedAndFallsBackWhenTooClose) {
    domain::UserSettings inverted{};
    inverted.calib_min = 3500u;
    inverted.calib_max = 1500u;
    inverted.plant_index = 99u;
    inverted.watering_point = 80u;
    inverted.watering_time_s = 250u;
    inverted.sanitizeCalibration();

    EXPECT_EQ(inverted.calib_min, 1500u);
    EXPECT_EQ(inverted.calib_max, 3500u);
    EXPECT_EQ(inverted.plant_index, 0u);
    EXPECT_EQ(inverted.watering_point, domain::UserSettings::kMaxWateringPoint);
    EXPECT_EQ(inverted.watering_time_s, domain::UserSettings::kMaxWateringTimeS);

    domain::UserSettings too_close{};
    too_close.calib_min = 2000u;
    too_close.calib_max = 2050u;
    too_close.watering_time_s = 0u;
    too_close.sanitizeCalibration();
    EXPECT_EQ(too_close.calib_min, domain::UserSettings::kDefaultCalibMin);
    EXPECT_EQ(too_close.calib_max, domain::UserSettings::kDefaultCalibMax);
    EXPECT_EQ(too_close.watering_time_s, domain::UserSettings::kDefaultWateringTimeS);
}

class SettingsStoreTest : public ::testing::Test {
protected:
    void SetUp() override {
        ASSERT_TRUE(mutex_.init());
    }

    ::testing::StrictMock<test_mocks::MockFlashStorage> flash_{};
    rtos::Mutex mutex_{};
    domain::SettingsStore store_{flash_, mutex_};
};

TEST_F(SettingsStoreTest, LoadUsesDefaultsWhenFlashIsErased) {
    EXPECT_CALL(flash_, load(_)).WillOnce(Return(false));

    store_.load(12345u);
    const domain::UserSettings cfg = store_.get();
    EXPECT_EQ(cfg.calib_min, domain::UserSettings::kDefaultCalibMin);
    EXPECT_EQ(cfg.calib_max, domain::UserSettings::kDefaultCalibMax);
    EXPECT_EQ(cfg.watering_point, domain::UserSettings::kDefaultWateringPoint);
    EXPECT_EQ(cfg.last_watering_rtc, 12345u);
    EXPECT_EQ(store_.bleEpoch(), 0u);
}

TEST_F(SettingsStoreTest, LoadRestoresAndSanitizesPersistedRecord) {
    domain::ports::PersistedRecord stored{};
    stored.calib_min = 1200u;
    stored.calib_max = 3800u;
    stored.watering_point = 40u;
    stored.watering_time = 0u; // invalid -> falls back to default (3s)
    stored.plant_index = 2u;
    stored.last_watering_rtc = 5000u;
    stored.ble_counter_epoch = 7000u;

    EXPECT_CALL(flash_, load(_))
        .WillOnce(DoAll(SetArgReferee<0>(stored), Return(true)));

    store_.load(9999u);
    const domain::UserSettings cfg = store_.get();
    EXPECT_EQ(cfg.calib_min, 1200u);
    EXPECT_EQ(cfg.calib_max, 3800u);
    EXPECT_EQ(cfg.watering_point, 40u);
    EXPECT_EQ(cfg.watering_time_s, domain::UserSettings::kDefaultWateringTimeS);
    EXPECT_EQ(cfg.plant_index, 2u);
    EXPECT_EQ(cfg.last_watering_rtc, 5000u);
    EXPECT_EQ(store_.bleEpoch(), 7000u);
}

TEST_F(SettingsStoreTest, UpdateAndSavePreservesBleEpochAndSanitizesInput) {
    EXPECT_CALL(flash_, load(_)).WillOnce(Return(false));
    store_.load(100u);

    domain::ports::PersistedRecord saved{};
    EXPECT_CALL(flash_, save(_)).WillOnce(DoAll(SaveArg<0>(&saved), Return(true)));
    ASSERT_TRUE(store_.updateBleEpoch(3000u));
    EXPECT_EQ(saved.ble_counter_epoch, 3000u);

    domain::UserSettings next{};
    next.calib_min = 3200u;
    next.calib_max = 1100u; // intentionally inverted
    next.watering_point = 45u;
    next.watering_time_s = 5u;
    next.plant_index = 1u;

    EXPECT_CALL(flash_, save(_)).WillOnce(DoAll(SaveArg<0>(&saved), Return(true)));
    ASSERT_TRUE(store_.updateAndSave(next));
    EXPECT_EQ(saved.calib_min, 1100u);
    EXPECT_EQ(saved.calib_max, 3200u);
    EXPECT_EQ(saved.ble_counter_epoch, 3000u);
}

} // namespace
