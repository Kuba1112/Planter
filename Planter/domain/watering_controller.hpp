/**
 * @file watering_controller.hpp
 * @brief Automatic watering cycle controller with safety interlocks (sensor fault,
 *        dry-run detection, anti-flooding cooldown, and low-battery lockout).
 */

#ifndef PLANTER_DOMAIN_WATERING_CONTROLLER_HPP_
#define PLANTER_DOMAIN_WATERING_CONTROLLER_HPP_

#include <cstdint>
#include "ports/i_power_control.hpp"
#include "ports/i_pump_actuator.hpp"
#include "ports/i_system_clock.hpp"
#include "sensor_service.hpp"
#include "settings.hpp"
#include "task_watchdog.hpp"
#include "telemetry_store.hpp"

namespace domain {

/** @brief Current phase of an active watering cycle (observed by UI). */
enum class WateringPhase : uint8_t {
    Idle = 0,
    Pumping,
    Soaking
};

/** @brief Safety fault state inhibiting automatic pump activation. */
enum class WateringFault : uint8_t {
    None = 0,
    SensorOutOfRange, /**< Soil ADC raw reading indicates shorted or disconnected probe. */
    DryRunNoWater,    /**< Consecutive pump pulses produced insufficient moisture increase. */
    LowBattery        /**< Battery voltage below safe pumping threshold (needs charging). */
};

/**
 * @brief Controls up to 3 pump-and-soak watering cycles with production safety guards.
 */
class WateringController {
public:
    static constexpr uint8_t  kMaxAttempts           = 3u;
    static constexpr uint8_t  kTargetMoisturePct     = 90u;
    static constexpr uint32_t kStabilizationTimeS    = 10u;

    /* Production safety thresholds */
    static constexpr uint16_t kMinValidSoilRaw       = 50u;
    static constexpr uint16_t kMaxValidSoilRaw       = 4080u;
    static constexpr uint16_t kMinPumpVoltageCentiV  = 345u; /* 3.45 V */
    static constexpr uint16_t kBatteryRecoveryCentiV = 355u; /* 3.55 V hysteresis */
    static constexpr uint8_t  kMinMoistureDeltaPct   = 3u;
    static constexpr uint8_t  kMaxDryAttempts        = 2u;
    static constexpr uint32_t kMinCooldownS          = 1800u; /* 30 minutes */

    WateringController(ports::IPumpActuator& pump,
                       SensorService& sensors,
                       SettingsStore& settings,
                       TelemetryStore& telemetry,
                       ports::IPowerControl& power,
                       ports::ISystemClock& clock,
                       TaskWatchdog* watchdog = nullptr);

    /** @return true if raw 12-bit soil ADC value lies within physical probe limits. */
    static bool isSoilRawValid(uint16_t raw);

    /**
     * @brief Update low-battery lockout state with hysteresis from a battery reading.
     * @param battery_centi_v Measured voltage in 0.01 V units (0 = unavailable/not yet read).
     */
    void evaluateBatteryState(uint16_t battery_centi_v);

    /** @return true if automatic watering is currently permitted (no fault, not in cooldown). */
    bool canStartWatering() const;

    /** @return true if the minimum post-watering cooldown window is still active. */
    bool isCooldownActive(uint32_t rtc_now) const;

    /**
     * @brief Execute the guarded watering procedure until target moisture, max attempts, or fault.
     */
    void runProcedure();

    /** @brief Clear latched SensorOutOfRange / DryRunNoWater faults (e.g. after refill/calibration). */
    void clearFault();

    /** @return Current watering phase for UI rendering. */
    WateringPhase phase() const { return phase_; }

    /** @return Active watering fault inhibiting automatic watering. */
    WateringFault fault() const { return fault_; }

    /** @return true if battery is below @ref kMinPumpVoltageCentiV (until recovery hysteresis). */
    bool isLowBattery() const { return low_battery_; }

private:
    void runSoakingWait();
    void checkinWatchdog();

    ports::IPumpActuator& pump_;
    SensorService& sensors_;
    SettingsStore& settings_;
    TelemetryStore& telemetry_;
    ports::IPowerControl& power_;
    ports::ISystemClock& clock_;
    TaskWatchdog* watchdog_;

    volatile WateringPhase phase_{WateringPhase::Idle};
    volatile WateringFault fault_{WateringFault::None};
    volatile bool low_battery_{false};
    bool has_completed_cycle_{false};
    uint32_t last_cycle_rtc_{0u};
};

} // namespace domain

#endif /* PLANTER_DOMAIN_WATERING_CONTROLLER_HPP_ */
