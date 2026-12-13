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
                                       TelemetryStore& telemetry,
                                       ports::IPowerControl& power,
                                       ports::ISystemClock& clock,
                                       TaskWatchdog* watchdog)
    : pump_(pump),
      sensors_(sensors),
      settings_(settings),
      telemetry_(telemetry),
      power_(power),
      clock_(clock),
      watchdog_(watchdog) {}

bool WateringController::isSoilRawValid(uint16_t raw) {
    return (raw >= kMinValidSoilRaw) && (raw <= kMaxValidSoilRaw);
}

void WateringController::evaluateBatteryState(uint16_t battery_centi_v) {
    if (battery_centi_v == 0u) {
        return;
    }

    if (battery_centi_v < kMinPumpVoltageCentiV) {
        low_battery_ = true;
        if (fault_ == WateringFault::None) {
            fault_ = WateringFault::LowBattery;
        }
    } else if (battery_centi_v >= kBatteryRecoveryCentiV) {
        low_battery_ = false;
        if (fault_ == WateringFault::LowBattery) {
            fault_ = WateringFault::None;
        }
    }
}

bool WateringController::isCooldownActive(uint32_t rtc_now) const {
    if (!has_completed_cycle_) {
        return false;
    }
    return (rtc_now - last_cycle_rtc_) < kMinCooldownS;
}

bool WateringController::canStartWatering() const {
    if ((fault_ != WateringFault::None) || low_battery_) {
        return false;
    }
    return !isCooldownActive(power_.rtcCounter());
}

void WateringController::clearFault() {
    has_completed_cycle_ = false;
    if (low_battery_) {
        fault_ = WateringFault::LowBattery;
    } else {
        fault_ = WateringFault::None;
    }
}

void WateringController::checkinWatchdog() {
    if (watchdog_ != nullptr) {
        watchdog_->checkin(WatchdogTask::Watering);
    }
}

void WateringController::runSoakingWait() {
    phase_ = WateringPhase::Soaking;

    const uint32_t start = clock_.nowMs();
    const uint32_t duration_ms = kStabilizationTimeS * 1000u;

    for (uint32_t i = 0u; i < kMaxSoakIterations; ++i) {
        checkinWatchdog();
        if ((clock_.nowMs() - start) > duration_ms) {
            break;
        }
        (void)sensors_.sampleSoil();
        clock_.delayMs(kSoakPollIntervalMs);
    }
}

void WateringController::runProcedure() {
    if (!canStartWatering()) {
        return;
    }

    /* 1. Pre-check battery voltage before enabling the high-current pump */
    (void)sensors_.sampleBattery();
    evaluateBatteryState(telemetry_.snapshot().battery_centi_v);
    if (low_battery_) {
        fault_ = WateringFault::LowBattery;
        phase_ = WateringPhase::Idle;
        return;
    }

    /* 2. Pre-check soil probe electrical integrity */
    uint8_t current_pct = sensors_.sampleSoil();
    if (!isSoilRawValid(telemetry_.snapshot().soil_raw)) {
        fault_ = WateringFault::SensorOutOfRange;
        phase_ = WateringPhase::Idle;
        return;
    }

    /* 3. Sanitize pump duration hard bounds [1..10 s] */
    UserSettings cfg = settings_.get();
    cfg.sanitizeCalibration();
    const uint32_t pump_ms = static_cast<uint32_t>(cfg.watering_time_s) * 1000u;

    uint8_t consecutive_dry_attempts = 0u;

    for (uint8_t attempt = 0u; attempt < kMaxAttempts; ++attempt) {
        checkinWatchdog();

        phase_ = WateringPhase::Pumping;
        pump_.softStart();
        clock_.delayMs(pump_ms);
        pump_.stop();

        runSoakingWait();

        const uint8_t after_pct = sensors_.sampleSoil();
        if (!isSoilRawValid(telemetry_.snapshot().soil_raw)) {
            fault_ = WateringFault::SensorOutOfRange;
            break;
        }

        if (after_pct >= kTargetMoisturePct) {
            break;
        }

        const bool moisture_increased =
            (after_pct > current_pct) && ((after_pct - current_pct) >= kMinMoistureDeltaPct);
        if (!moisture_increased) {
            ++consecutive_dry_attempts;
            if (consecutive_dry_attempts >= kMaxDryAttempts) {
                fault_ = WateringFault::DryRunNoWater;
                break;
            }
        } else {
            consecutive_dry_attempts = 0u;
        }

        current_pct = after_pct;
    }

    phase_ = WateringPhase::Idle;
    const uint32_t rtc_now = power_.rtcCounter();
    last_cycle_rtc_ = rtc_now;
    has_completed_cycle_ = true;

    if (fault_ == WateringFault::None) {
        (void)settings_.updateLastWatering(rtc_now);
    }
}

} // namespace domain
