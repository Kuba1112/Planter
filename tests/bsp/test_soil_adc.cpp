#include <gtest/gtest.h>
#include <gmock/gmock.h>

#include "fakes/fff_hal.hpp"
#include "mocks/bsp_mocks.hpp"
#include "soil_adc.hpp"

namespace {

using ::testing::InSequence;

class SoilAdcTest : public ::testing::Test {
protected:
    void SetUp() override {
        test_fakes::resetHalFakes();
        hadc_.Instance = &adc_regs_;
    }

    ADC_TypeDef adc_regs_{};
    ADC_HandleTypeDef hadc_{};
    ::testing::StrictMock<test_mocks::MockPowerControl> power_{};
};

TEST_F(SoilAdcTest, ReadRawFilteredPowersSensorAveragesSixteenSamplesAndPowersDown) {
    {
        InSequence seq;
        EXPECT_CALL(power_, sensorsPowerUp());
        EXPECT_CALL(power_, sensorsPowerDown());
    }

    uint32_t seq_vals[16];
    for (int i = 0; i < 16; ++i) {
        seq_vals[i] = (i % 2 == 0) ? 2000u : 2200u; // exact average = 2100
    }
    SET_RETURN_SEQ(HAL_ADC_GetValue, seq_vals, 16);

    bsp::SoilAdc soil(&hadc_, power_);
    EXPECT_EQ(soil.readRawFiltered(), 2100u);
    EXPECT_EQ(HAL_ADC_Start_fake.call_count, 16u);
    EXPECT_EQ(osDelay_fake.call_count, 1u);
    EXPECT_EQ(osDelay_fake.arg0_val, 35u);
}

TEST_F(SoilAdcTest, WatchdogThresholdReadsAndWritesHardwareRegisters) {
    bsp::SoilAdc soil(&hadc_, power_);
    adc_regs_.LTR = 123u;

    soil.setWatchdogThreshold(2750u);
    EXPECT_EQ(adc_regs_.HTR, 2750u);
    EXPECT_EQ(adc_regs_.LTR, 0u);
    EXPECT_EQ(soil.watchdogThreshold(), 2750u);
}

TEST_F(SoilAdcTest, NullHandleReturnsSafeDefaults) {
    bsp::SoilAdc soil(nullptr, power_);
    EXPECT_EQ(soil.readRawFiltered(), 0u);
    EXPECT_EQ(soil.watchdogThreshold(), 4095u);
}

} // namespace
