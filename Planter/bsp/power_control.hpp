/**
 * @file power_control.hpp
 * @brief STM32F103 power rails, RTC counter/alarm, and STOP mode control.
 */

#ifndef PLANTER_BSP_POWER_CONTROL_HPP_
#define PLANTER_BSP_POWER_CONTROL_HPP_

#include <cstdint>
#include "main.h"
#include "ports/i_power_control.hpp"

namespace bsp {

/**
 * @brief Controls sensor power rail, RTC timekeeping, and STM32 STOP sleep mode.
 */
class PowerControl final : public domain::ports::IPowerControl {
public:
    static constexpr uint32_t kNominalLsiHz   = 40000u;
    static constexpr uint32_t kMinValidLsiHz  = 28000u;
    static constexpr uint32_t kMaxValidLsiHz  = 62000u;
    static constexpr uint32_t kCalibPrl       = 3999u; /* 4000 LSI cycles per RTC tick (~100 ms) */
    static constexpr uint32_t kCalibTicks     = 2u;    /* 8000 LSI cycles total (~200 ms) */
    static constexpr uint32_t kCalibLsiCycles = (kCalibPrl + 1u) * kCalibTicks;
    static constexpr uint32_t kSensorPowerSettleMs = 35u;

    /**
     * @brief Construct power controller bound to MCU RTC, ADC, and sensor power GPIO.
     */
    PowerControl(RTC_HandleTypeDef* hrtc,
                 ADC_HandleTypeDef* hadc,
                 GPIO_TypeDef* sensor_pwr_port,
                 uint16_t sensor_pwr_pin);

    /** @brief Configure unused PC/PD pins as analog and disable DBG in STOP mode. */
    void configureUnusedPins();

    /**
     * @brief Measure actual LSI oscillator frequency against HSI-clocked HAL_GetTick()
     *        and program hardware RTC->PRL for accurate 1 Hz timekeeping in STOP mode.
     * @return Calibrated LSI frequency in Hz (falls back to 40000 Hz on timeout/out-of-range).
     */
    uint32_t calibrateLsiRtc();

    /** @brief Pure math helper converting measured ms for @ref kCalibLsiCycles into clamped LSI Hz. */
    static uint32_t computeCalibratedLsiHz(uint32_t elapsed_ms);

    /** @return Last calibrated LSI frequency in Hz. */
    uint32_t calibratedLsiHz() const { return calibrated_lsi_hz_; }

    /** @brief Enable sensor power rail (refcounted; settles & calibrates on 0 -> 1 transition). */
    void sensorsPowerUp() override;

    /** @brief Release sensor power rail (refcounted; stops ADC & powers down on 1 -> 0 transition). */
    void sensorsPowerDown() override;

    /** @return Current active sensor power reference count. */
    uint8_t sensorPowerRefCount() const;

    /** @return Synchronized 32-bit RTC counter value in seconds. */
    uint32_t rtcCounter() const override;

    using ShouldSleepFn = bool (*)(void*);

    /**
     * @brief Atomically check @p should_sleep under disabled IRQs and enter STM32 STOP mode.
     * @param seconds_to_sleep Wakeup alarm offset in seconds.
     * @param should_sleep     Optional predicate verified atomically before WFI (abort if false).
     * @param ctx              Opaque context passed to @p should_sleep.
     * @return true if STOP mode was entered, false if aborted because a wakeup occurred first.
     */
    bool enterStopMode(uint32_t seconds_to_sleep,
                       ShouldSleepFn should_sleep = nullptr,
                       void* ctx = nullptr);

    /**
     * @brief Lean RTC Alarm ISR handler: clears EXTI17 and ALRF without busy-wait polling.
     */
    static void handleRtcAlarmIrq();

private:
    void setRtcAlarmSeconds(uint32_t seconds_to_sleep);
    void clearRtcAlarmFlagSync();
    void writeRtcPrescalerAndCounter(uint32_t prl, bool restore_counter, uint32_t counter_val);

    RTC_HandleTypeDef* hrtc_;
    ADC_HandleTypeDef* hadc_;
    GPIO_TypeDef* sensor_pwr_port_;
    uint16_t sensor_pwr_pin_;
    volatile uint8_t sensor_power_refcount_{0u};
    bool adc_calibrated_{false};
    uint32_t calibrated_lsi_hz_{kNominalLsiHz};
};

} // namespace bsp

#endif /* PLANTER_BSP_POWER_CONTROL_HPP_ */
