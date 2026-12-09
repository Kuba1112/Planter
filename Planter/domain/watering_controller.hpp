/**
 * @file watering_controller.hpp
 * @brief Automatic watering cycle controller (pump + soak + re-check, up to 3 attempts).
 */

#ifndef PLANTER_DOMAIN_WATERING_CONTROLLER_HPP_
#define PLANTER_DOMAIN_WATERING_CONTROLLER_HPP_

#include <cstdint>
#include "power_control.hpp"
#include "pump_actuator.hpp"
#include "sensor_service.hpp"
#include "settings.hpp"

namespace domain {

/** @brief Current phase of an active watering cycle (observed by UI). */
enum class WateringPhase : uint8_t {
    Idle = 0,
    Pumping,
    Soaking
};

/**
 * @brief Controls up to 3 pump-and-soak watering cycles and persists the watering timestamp.
 */
class WateringController {
public:
    static constexpr uint8_t  kMaxAttempts = 3u;
    static constexpr uint8_t  kTargetMoisturePct = 90u;
    static constexpr uint32_t kStabilizationTimeS = 10u;

    WateringController(bsp::PumpActuator& pump,
                       SensorService& sensors,
                       SettingsStore& settings,
                       bsp::PowerControl& power);

    /**
     * @brief Execute the full watering procedure until soil reaches target moisture or max attempts.
     */
    void runProcedure();

    /** @return Current watering phase for UI rendering. */
    WateringPhase phase() const { return phase_; }

private:
    void runSoakingWait();

    bsp::PumpActuator& pump_;
    SensorService& sensors_;
    SettingsStore& settings_;
    bsp::PowerControl& power_;
    volatile WateringPhase phase_{WateringPhase::Idle};
};

} // namespace domain

#endif /* PLANTER_DOMAIN_WATERING_CONTROLLER_HPP_ */
