#include <gtest/gtest.h>

#include <vector>

#include "battery_adc.hpp"
#include "fakes/fff_hal.hpp"
#include "fakes/rtos_host_inspect.hpp"
#include "mutex.hpp"

namespace {

uint32_t g_active_channel = 0u;
uint32_t g_channel_sample_idx = 0u;

HAL_StatusTypeDef configChannelTracker(ADC_HandleTypeDef*, ADC_ChannelConfTypeDef* cfg) {
    g_active_channel = cfg->Channel;
    g_channel_sample_idx = 0u;
    return HAL_OK;
}

uint32_t adcValueByChannel(ADC_HandleTypeDef*) {
    const uint32_t idx = g_channel_sample_idx++;
    // First conversion after channel switch must be discarded by BatteryAdc!
    if (idx == 0u) {
        return 4095u; // Garbage spike on first sample
    }
    if (g_active_channel == ADC_CHANNEL_VREFINT) {
        return 1489u; // ~1.20 V when VDDA = 3.30 V
    }
    if (g_active_channel == ADC_CHANNEL_2) {
        return 2482u; // ~2.00 V after 1M+1M divider => Vbat = 4.00 V (400 centiV)
    }
    return 0u;
}

class BatteryAdcTest : public ::testing::Test {
protected:
    void SetUp() override {
        test_fakes::resetHalFakes();
        rtos::host_stats::reset();
        ASSERT_TRUE(adc_mutex_.init());
        g_active_channel = 0u;
        g_channel_sample_idx = 0u;
        hadc_.Instance = &adc_regs_;
    }

    ADC_TypeDef adc_regs_{};
    ADC_HandleTypeDef hadc_{};
    rtos::Mutex adc_mutex_{};
};

TEST_F(BatteryAdcTest, DiscardsFirstSampleComputesVrefCompensatedVoltageAndRestoresChannel) {
    HAL_ADC_ConfigChannel_fake.custom_fake = configChannelTracker;
    HAL_ADC_GetValue_fake.custom_fake = adcValueByChannel;
    adc_regs_.CR2 = ADC_CR2_TSVREFE;

    bsp::BatteryAdc battery(&hadc_, adc_mutex_);
    const uint16_t centi_v = battery.readVoltageCentiV();

    // (2482 * 240 + 744) / 1489 = 400 centiV (4.00 V)
    EXPECT_EQ(centi_v, 400u);
    // Must restore ADC to soil channel (ADC_CHANNEL_7) after measurement
    EXPECT_EQ(g_active_channel, static_cast<uint32_t>(ADC_CHANNEL_7));
    // Must stop ADC and clear TSVREFE to prevent ~650-800 uA leak in STOP mode
    EXPECT_EQ(HAL_ADC_Stop_fake.call_count, 1u);
    EXPECT_EQ(adc_regs_.CR2 & ADC_CR2_TSVREFE, 0u);
    // 2 channels * (1 discarded + 32 averaged) = 66 conversions
    EXPECT_EQ(HAL_ADC_Start_fake.call_count, 66u);
    EXPECT_EQ(rtos::host_stats::g_mutex_locks, 1u);
    EXPECT_EQ(rtos::host_stats::g_mutex_unlocks, 1u);
}

TEST_F(BatteryAdcTest, ReturnsZeroOnNullHandleOrZeroVref) {
    bsp::BatteryAdc null_battery(nullptr, adc_mutex_);
    EXPECT_EQ(null_battery.readVoltageCentiV(), 0u);

    adc_regs_.CR2 = ADC_CR2_TSVREFE;
    HAL_ADC_GetValue_fake.return_val = 0u;
    bsp::BatteryAdc battery(&hadc_, adc_mutex_);
    EXPECT_EQ(battery.readVoltageCentiV(), 0u);
    EXPECT_EQ(HAL_ADC_Stop_fake.call_count, 1u);
    EXPECT_EQ(adc_regs_.CR2 & ADC_CR2_TSVREFE, 0u);
}

TEST_F(BatteryAdcTest, LipoSocLutInterpolationAndClamping) {
    EXPECT_EQ(bsp::BatteryAdc::convertVoltageToPercent(425u), 100u);
    EXPECT_EQ(bsp::BatteryAdc::convertVoltageToPercent(418u), 100u);
    EXPECT_EQ(bsp::BatteryAdc::convertVoltageToPercent(400u), 80u);
    EXPECT_EQ(bsp::BatteryAdc::convertVoltageToPercent(385u), 55u); // midpoint between 3800(45%) and 3900(65%)
    EXPECT_EQ(bsp::BatteryAdc::convertVoltageToPercent(370u), 20u);
    EXPECT_EQ(bsp::BatteryAdc::convertVoltageToPercent(330u), 0u);
    EXPECT_EQ(bsp::BatteryAdc::convertVoltageToPercent(290u), 0u);
}

} // namespace
