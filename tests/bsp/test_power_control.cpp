#include <gtest/gtest.h>

#include <cstdint>

#include "fakes/fff_hal.hpp"
#include "fakes/rtos_host_inspect.hpp"
#include "power_control.hpp"

namespace {

bool alwaysTrue(void*) { return true; }
bool alwaysFalse(void*) { return false; }

class PowerControlTest : public ::testing::Test {
protected:
    void SetUp() override {
        test_fakes::resetHalFakes();
        rtos::host_stats::reset();
        hrtc_.Instance = &g_stub_rtc;
        hadc_.Instance = &adc_regs_;
    }

    ADC_TypeDef adc_regs_{};
    RTC_HandleTypeDef hrtc_{};
    ADC_HandleTypeDef hadc_{};
    GPIO_TypeDef gpio_port_{};
};

TEST_F(PowerControlTest, SensorPowerRefcountOnlyTogglesHardwareOnZeroTransitions) {
    bsp::PowerControl power(&hrtc_, &hadc_, &gpio_port_, GPIO_PIN_15);
    EXPECT_EQ(power.sensorPowerRefCount(), 0u);

    // 0 -> 1: physically powers ON, delays 100 ms, calibrates ADC
    power.sensorsPowerUp();
    EXPECT_EQ(power.sensorPowerRefCount(), 1u);
    EXPECT_EQ(HAL_GPIO_WritePin_fake.call_count, 1u);
    EXPECT_EQ(HAL_GPIO_WritePin_fake.arg2_val, GPIO_PIN_SET);
    EXPECT_EQ(osDelay_fake.call_count, 1u);
    EXPECT_EQ(HAL_ADCEx_Calibration_Start_fake.call_count, 1u);

    // 1 -> 2: already powered ON, no redundant GPIO write / delay / calibration
    power.sensorsPowerUp();
    EXPECT_EQ(power.sensorPowerRefCount(), 2u);
    EXPECT_EQ(HAL_GPIO_WritePin_fake.call_count, 1u);
    EXPECT_EQ(osDelay_fake.call_count, 1u);
    EXPECT_EQ(HAL_ADCEx_Calibration_Start_fake.call_count, 1u);

    // 2 -> 1: still in use, must NOT power down hardware yet
    power.sensorsPowerDown();
    EXPECT_EQ(power.sensorPowerRefCount(), 1u);
    EXPECT_EQ(HAL_ADC_Stop_fake.call_count, 0u);
    EXPECT_EQ(HAL_GPIO_WritePin_fake.call_count, 1u);

    // 1 -> 0: last user released, stops ADC and pulls SENSOR_POWER LOW
    power.sensorsPowerDown();
    EXPECT_EQ(power.sensorPowerRefCount(), 0u);
    EXPECT_EQ(HAL_ADC_Stop_fake.call_count, 1u);
    EXPECT_EQ(HAL_GPIO_WritePin_fake.call_count, 2u);
    EXPECT_EQ(HAL_GPIO_WritePin_fake.arg2_val, GPIO_PIN_RESET);
}

TEST_F(PowerControlTest, EnterStopModeAbortsAtomicallyWhenWakeupPredicateIsFalse) {
    bsp::PowerControl power(&hrtc_, &hadc_, &gpio_port_, GPIO_PIN_15);

    const bool entered = power.enterStopMode(15u, &alwaysFalse, nullptr);
    EXPECT_FALSE(entered);
    EXPECT_EQ(HAL_PWR_EnterSTOPMode_fake.call_count, 0u);
    EXPECT_EQ(HAL_SuspendTick_fake.call_count, 0u);
    EXPECT_EQ(HAL_ResumeTick_fake.call_count, 0u);
    EXPECT_NE(g_stub_systick.CTRL & SysTick_CTRL_TICKINT_Msk, 0u);
}

TEST_F(PowerControlTest, EnterStopModeProgramsRtcAlarmSuspendsAndResumesTick) {
    g_stub_rtc.CNTH = 0u;
    g_stub_rtc.CNTL = 100u;

    bsp::PowerControl power(&hrtc_, &hadc_, &gpio_port_, GPIO_PIN_15);
    const bool entered = power.enterStopMode(15u, &alwaysTrue, nullptr);

    EXPECT_TRUE(entered);
    EXPECT_EQ(g_stub_rtc.ALRH, 0u);
    EXPECT_EQ(g_stub_rtc.ALRL, 115u);
    EXPECT_EQ(HAL_SuspendTick_fake.call_count, 1u);
    EXPECT_EQ(HAL_PWR_EnterSTOPMode_fake.call_count, 1u);
    EXPECT_EQ(HAL_ResumeTick_fake.call_count, 1u);
    EXPECT_NE(g_stub_systick.CTRL & SysTick_CTRL_TICKINT_Msk, 0u);
}

TEST_F(PowerControlTest, RtcAlarmIrqClearsAlrfWithoutSpinningWhenRtoffReady) {
    g_stub_rtc.CRL = RTC_CRL_RTOFF | RTC_CRL_ALRF;
    bsp::PowerControl::handleRtcAlarmIrq();
    EXPECT_EQ(g_stub_rtc.CRL & RTC_CRL_ALRF, 0u);

    // When RTOFF is 0 (write busy), ISR returns immediately without hanging
    g_stub_rtc.CRL = RTC_CRL_ALRF;
    bsp::PowerControl::handleRtcAlarmIrq();
    EXPECT_NE(g_stub_rtc.CRL & RTC_CRL_ALRF, 0u);
}

} // namespace
