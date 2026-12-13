/**
 * @file watering_controller.cpp
 * @brief Implementation of @ref domain::WateringController.
 */

#include "watering_controller.hpp"

namespace domain {

namespace {
constexpr uint32_t kSoakPollIntervalMs = 800u;
constexpr uint32_t kMaxSoakIterations = 32u; /* Bounded upper limit (Power of Ten Rule 2) */
} // namespace

WateringController::WateringController(ports::IPumpActuator& pump,
                                       SensorService& sensors,
                                       SettingsStore& settings,
                                       ports::IPowerControl& power,
                                       ports::ISystemClock& clock)
    : pump_(pump),
      sensors_(sensors),
      settings_(settings),
      power_(power),
      clock_(clock) {}

void WateringController::runSoakingWait() {
    phase_ = WateringPhase::Soaking;

    const uint32_t start = clock_.nowMs();
    const uint32_t duration_ms = kStabilizationTimeS * 1000u;

    for (uint32_t i = 0u; i < kMaxSoakIterations; ++i) {
        if ((clock_.nowMs() - start) > duration_ms) {
            break;
        }
        (void)sensors_.sampleSoil();
        clock_.delayMs(kSoakPollIntervalMs);
    }
}

void WateringController::runProcedure() {
    const UserSettings cfg = settings_.get();
    const uint32_t pump_ms = static_cast<uint32_t>(cfg.watering_time_s) * 1000u;

    for (uint8_t attempt = 0u; attempt < kMaxAttempts; ++attempt) {
        phase_ = WateringPhase::Pumping;
        pump_.softStart();
        clock_.delayMs(pump_ms);
        pump_.stop();

        runSoakingWait();

        const uint8_t soil_pct = sensors_.sampleSoil();
        if (soil_pct >= kTargetMoisturePct) {
            break;
        }
    }

    phase_ = WateringPhase::Idle;
    (void)settings_.updateLastWatering(power_.rtcCounter());
}

} // namespace domain
