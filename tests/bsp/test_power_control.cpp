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

    // 0 -> 1: physically powers ON, settles 35 ms, calibrates ADC once
    power.sensorsPowerUp();
    EXPECT_EQ(power.sensorPowerRefCount(), 1u);
    EXPECT_EQ(HAL_GPIO_WritePin_fake.call_count, 1u);
    EXPECT_EQ(HAL_GPIO_WritePin_fake.arg2_val, GPIO_PIN_SET);
    EXPECT_EQ(osDelay_fake.call_count, 1u);
    EXPECT_EQ(osDelay_fake.arg0_val, bsp::PowerControl::kSensorPowerSettleMs);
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

    // Second 0 -> 1 cycle: re-powers rail and settles, but skips redundant ADC calibration
    power.sensorsPowerUp();
    EXPECT_EQ(osDelay_fake.call_count, 2u);
    EXPECT_EQ(HAL_ADCEx_Calibration_Start_fake.call_count, 1u);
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
    adc_regs_.CR2 = ADC_CR2_TSVREFE;
    g_stub_pwr.CR = PWR_CR_PVDE;

    static bool pvd_disabled_during_stop = false;
    pvd_disabled_during_stop = false;
    HAL_PWR_EnterSTOPMode_fake.custom_fake = [](uint32_t, uint8_t) {
        pvd_disabled_during_stop = ((g_stub_pwr.CR & PWR_CR_PVDE) == 0u);
    };

    bsp::PowerControl power(&hrtc_, &hadc_, &gpio_port_, GPIO_PIN_15);
    const bool entered = power.enterStopMode(15u, &alwaysTrue, nullptr);

    EXPECT_TRUE(entered);
    EXPECT_EQ(g_stub_rtc.ALRH, 0u);
    EXPECT_EQ(g_stub_rtc.ALRL, 115u);
    EXPECT_EQ(HAL_ADC_Stop_fake.call_count, 1u);
    EXPECT_EQ(adc_regs_.CR2 & ADC_CR2_TSVREFE, 0u);
    EXPECT_TRUE(pvd_disabled_during_stop);
    EXPECT_NE(g_stub_pwr.CR & PWR_CR_PVDE, 0u);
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

TEST_F(PowerControlTest, ComputeCalibratedLsiHzHandlesNominalDriftAndOutOfRangeFallback) {
    // 8000 LSI cycles in 200 ms -> exact 40 000 Hz
    EXPECT_EQ(bsp::PowerControl::computeCalibratedLsiHz(200u), 40000u);
    // Slow silicon: 8000 cycles in 250 ms -> 32 000 Hz
    EXPECT_EQ(bsp::PowerControl::computeCalibratedLsiHz(250u), 32000u);
    // Fast silicon: 8000 cycles in 160 ms -> 50 000 Hz
    EXPECT_EQ(bsp::PowerControl::computeCalibratedLsiHz(160u), 50000u);
    // Out-of-range / zero -> safe nominal fallback 40 000 Hz
    EXPECT_EQ(bsp::PowerControl::computeCalibratedLsiHz(0u), 40000u);
    EXPECT_EQ(bsp::PowerControl::computeCalibratedLsiHz(50u), 40000u);
    EXPECT_EQ(bsp::PowerControl::computeCalibratedLsiHz(1000u), 40000u);
}

TEST_F(PowerControlTest, CalibrateLsiRtcProgramsHardwarePrescalerAndRestoresCounter) {
    g_stub_rtc.CNTH = 0u;
    g_stub_rtc.CNTL = 1234u;

    // Simulate slow 36 000 Hz LSI (8000 cycles -> ~222 ms):
    // Call 1 (sync_start): tick=0, CNTL=1234
    // Call 2 (sync loop):  tick=10, CNTL advances to 1235 -> edge synced!
    // Call 3 (t0):         tick=10
    // Call 4 (meas loop):  tick=120, CNTL=1236
    // Call 5 (meas loop):  tick=232, CNTL=1237 (target 1235+2 reached!)
    // Call 6 (elapsed_ms): tick=232 -> elapsed = 222 ms -> 8000*1000/222 = 36036 Hz
    static int tick_step = 0;
    tick_step = 0;
    HAL_GetTick_fake.custom_fake = []() -> uint32_t {
        ++tick_step;
        if (tick_step == 1) { return 0u; }
        if (tick_step == 2) { g_stub_rtc.CNTL = 1235u; return 10u; }
        if (tick_step == 3) { return 10u; }
        if (tick_step == 4) { g_stub_rtc.CNTL = 1236u; return 120u; }
        g_stub_rtc.CNTL = 1237u;
        return 232u;
    };

    bsp::PowerControl power(&hrtc_, &hadc_, &gpio_port_, GPIO_PIN_15);
    const uint32_t hz = power.calibrateLsiRtc();

    EXPECT_EQ(hz, 36036u);
    EXPECT_EQ(power.calibratedLsiHz(), 36036u);
    const uint32_t programmed_prl = (g_stub_rtc.PRLH << 16u) | g_stub_rtc.PRLL;
    EXPECT_EQ(programmed_prl, 36035u);
    EXPECT_EQ(g_stub_rtc.CNTL, 1234u);
}

} // namespace
