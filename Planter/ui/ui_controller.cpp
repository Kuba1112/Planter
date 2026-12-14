/**
 * @file ui_controller.cpp
 * @brief Implementation of @ref ui::UiController using framebuffer @ref ui::DisplayRenderer.
 */

#include "ui_controller.hpp"
#include "plant_profile.hpp"

namespace ui {

namespace {
constexpr uint32_t kMenuPollStepMs = 50u;
constexpr uint32_t kMaxUiLoopIter  = 10000u; /* Bounded upper limit (Power of Ten Rule 2) */
using domain::ports::ButtonId;
} // namespace

UiController::UiController(DisplayRenderer& renderer,
                           domain::TelemetryStore& telemetry,
                           domain::SettingsStore& settings,
                           domain::PlantStatsTracker& stats,
                           domain::SensorService& sensors,
                           domain::ports::ISoilAdc& soil_adc,
                           domain::ports::IPowerControl& power,
                           domain::ports::IButtons& buttons,
                           domain::ports::ISystemClock& clock,
                           domain::TaskWatchdog* watchdog)
    : renderer_(renderer),
      telemetry_(telemetry),
      settings_(settings),
      stats_(stats),
      sensors_(sensors),
      soil_adc_(soil_adc),
      power_(power),
      buttons_(buttons),
      clock_(clock),
      watchdog_(watchdog) {}

void UiController::setDiagnosticsProvider(DiagnosticsProvider provider, void* ctx) {
    diagnostics_provider_ = provider;
    diagnostics_ctx_ = ctx;
}

void UiController::checkinWatchdog() {
    if (watchdog_ != nullptr) {
        watchdog_->checkin(domain::WatchdogTask::Gui);
    }
}

void UiController::showHome() {
    last_watering_phase_ = domain::WateringPhase::Idle;
    home_cache_.valid = false;
    renderer_.invalidateAll();
    refreshHome();
}

void UiController::refreshHome() {
    const domain::TelemetrySnapshot snap = telemetry_.snapshot();
    const domain::UserSettings cfg = settings_.get();
    if (home_cache_.valid &&
        (home_cache_.plant_index == cfg.plant_index) &&
        (home_cache_.battery_pct == snap.battery_pct) &&
        (home_cache_.temp_c_x100 == snap.temp_c_x100) &&
        (home_cache_.air_hum_pct == snap.air_hum_pct) &&
        (home_cache_.soil_hum_pct == snap.soil_hum_pct) &&
        (home_cache_.watering_point == cfg.watering_point)) {
        return;
    }

    home_cache_.valid = true;
    home_cache_.plant_index = cfg.plant_index;
    home_cache_.battery_pct = snap.battery_pct;
    home_cache_.temp_c_x100 = snap.temp_c_x100;
    home_cache_.air_hum_pct = snap.air_hum_pct;
    home_cache_.soil_hum_pct = snap.soil_hum_pct;
    home_cache_.watering_point = cfg.watering_point;

    renderer_.renderHomeScreen(domain::plantProfileAt(cfg.plant_index).name,
                               snap.battery_pct,
                               snap.temp_c_x100,
                               snap.air_hum_pct,
                               snap.soil_hum_pct,
                               cfg.watering_point);
    renderer_.flush();
}

void UiController::renderWatering(domain::WateringPhase phase) {
    const domain::TelemetrySnapshot snap = telemetry_.snapshot();
    last_watering_phase_ = phase;

    if (phase == domain::WateringPhase::Pumping) {
        renderer_.renderWateringScreen(snap.soil_hum_pct);
        renderer_.flush();
    } else if (phase == domain::WateringPhase::Soaking) {
        renderer_.renderSoakingScreen(snap.soil_hum_pct,
                                      domain::WateringController::kTargetMoisturePct);
        renderer_.flush();
    }
}

void UiController::renderWateringFault(domain::WateringFault fault) {
    if (fault == domain::WateringFault::LowBattery) {
        renderer_.renderWateringFaultScreen("Low Battery",
                                            "Watering disabled",
                                            "Planter needs",
                                            "charging");
        renderer_.flush();
    } else if (fault == domain::WateringFault::DryRunNoWater) {
        renderer_.renderWateringFaultScreen("No Water!",
                                            "Watering disabled",
                                            "Refill tank, then",
                                            "save in Settings");
        renderer_.flush();
    } else if (fault == domain::WateringFault::SensorOutOfRange) {
        renderer_.renderWateringFaultScreen("Sensor Error",
                                            "Watering disabled",
                                            "Check soil probe",
                                            "and calibrate");
        renderer_.flush();
    }
}

void UiController::sleep() {
    last_watering_phase_ = domain::WateringPhase::Idle;
    home_cache_.valid = false;
    renderer_.sleep();
}

void UiController::wakeup() {
    renderer_.wakeup();
    showHome();
}

bool UiController::runDetailsScreen() {
    (void)sensors_.sampleBattery();
    const domain::TelemetrySnapshot snap = telemetry_.snapshot();
    const domain::UserSettings cfg = settings_.get();
    const uint32_t rtc_now = power_.rtcCounter();
    const uint32_t hours_ago = (rtc_now >= cfg.last_watering_rtc)
                                   ? ((rtc_now - cfg.last_watering_rtc) / 3600u)
                                   : 0u;

    const uint8_t volts = static_cast<uint8_t>(snap.battery_centi_v / 100u);
    const uint8_t cents = static_cast<uint8_t>(snap.battery_centi_v % 100u);
    renderer_.renderDetailsScreen(volts, cents, snap.battery_pct, hours_ago);
    renderer_.flush();

    const uint32_t opened_at = clock_.nowMs();
    for (uint32_t i = 0u; i < kMaxUiLoopIter; ++i) {
        checkinWatchdog();
        if ((clock_.nowMs() - opened_at) > kInactivityTimeoutMs) {
            return true;
        }
        if (buttons_.consumeClick(ButtonId::A) ||
            buttons_.consumeClick(ButtonId::B)) {
            return false;
        }
        if (buttons_.consumeClick(ButtonId::C)) {
            return runDiagnosticsScreen();
        }
        clock_.delayMs(kMenuPollStepMs);
    }
    return true;
}

bool UiController::runDiagnosticsScreen() {
    const DiagnosticsInfo info = (diagnostics_provider_ != nullptr)
                                     ? diagnostics_provider_(diagnostics_ctx_)
                                     : DiagnosticsInfo{};
    renderer_.renderDiagnosticsScreen(info);
    renderer_.flush();

    const uint32_t opened_at = clock_.nowMs();
    for (uint32_t i = 0u; i < kMaxUiLoopIter; ++i) {
        checkinWatchdog();
        if ((clock_.nowMs() - opened_at) > kInactivityTimeoutMs) {
            return true;
        }
        if (buttons_.consumeClick(ButtonId::A) ||
            buttons_.consumeClick(ButtonId::B) ||
            buttons_.consumeClick(ButtonId::C)) {
            return false;
        }
        clock_.delayMs(kMenuPollStepMs);
    }
    return true;
}

bool UiController::runLightLuxScreen() {
    uint32_t last_print = 0u;
    const uint32_t opened_at = clock_.nowMs();

    for (uint32_t i = 0u; i < kMaxUiLoopIter; ++i) {
        checkinWatchdog();
        if ((clock_.nowMs() - opened_at) > kInactivityTimeoutMs) {
            return true;
        }
        if ((last_print == 0u) || ((clock_.nowMs() - last_print) > 500u)) {
            const domain::TelemetrySnapshot snap = telemetry_.snapshot();
            renderer_.renderLightLuxScreen(snap.light_lux);
            renderer_.flush();
            last_print = clock_.nowMs();
        }
        if (buttons_.consumeClick(ButtonId::A) ||
            buttons_.consumeClick(ButtonId::B) ||
            buttons_.consumeClick(ButtonId::C)) {
            return false;
        }
        clock_.delayMs(kMenuPollStepMs);
    }
    return true;
}

bool UiController::runDataScreen() {
    const domain::UserSettings cfg = settings_.get();
    const domain::PlantEvaluation eval = stats_.evaluateLastDay(cfg.plant_index);

    renderer_.renderDataScreen(eval.ready, eval.light_status, eval.temp_status, eval.hum_status);
    renderer_.flush();

    const uint32_t opened_at = clock_.nowMs();
    for (uint32_t i = 0u; i < kMaxUiLoopIter; ++i) {
        checkinWatchdog();
        if ((clock_.nowMs() - opened_at) > kInactivityTimeoutMs) {
            return true;
        }
        if (buttons_.consumeClick(ButtonId::A) ||
            buttons_.consumeClick(ButtonId::B)) {
            return false;
        }
        if (buttons_.consumeClick(ButtonId::C)) {
            return runLightLuxScreen();
        }
        clock_.delayMs(kMenuPollStepMs);
    }
    return true;
}

bool UiController::measureCalibrationStep(const char* prompt_line1, uint16_t& out_raw) {
    const uint32_t step_start = clock_.nowMs();
    for (uint32_t i = 0u; i < kMaxUiLoopIter; ++i) {
        checkinWatchdog();
        if ((clock_.nowMs() - step_start) > kCalibTimeoutMs) {
            return false;
        }
        const uint16_t raw = sensors_.readSoilRaw();
        renderer_.renderCalibrationStep(prompt_line1, raw);
        renderer_.flush();

        clock_.delayMs(80u);
        if (buttons_.consumeClick(ButtonId::C)) {
            out_raw = raw;
            return true;
        }
    }
    return false;
}

bool UiController::runCalibration(domain::UserSettings& draft) {
    const uint16_t old_htr = soil_adc_.watchdogThreshold();
    soil_adc_.setWatchdogThreshold(4095u);

    uint16_t dry_raw = draft.calib_max;
    uint16_t wet_raw = draft.calib_min;

    bool ok = measureCalibrationStep("Calib: DRY soil", dry_raw);
    if (ok) {
        clock_.delayMs(200u);
        ok = measureCalibrationStep("Calib: WET soil", wet_raw);
    }

    soil_adc_.setWatchdogThreshold(old_htr);

    if (ok) {
        draft.calib_max = dry_raw;
        draft.calib_min = wet_raw;
        draft.sanitizeCalibration();
        renderer_.renderMessageScreen("Calibration", "Calibration", "complete!");
    } else {
        renderer_.renderMessageScreen("Calibration", "Calibration", "cancelled");
    }
    renderer_.flush();
    clock_.delayMs(2000u);
    return !ok;
}

bool UiController::askCalibration(domain::UserSettings& draft) {
    renderer_.renderCalibrationPrompt();
    renderer_.flush();

    const uint32_t asked_at = clock_.nowMs();
    for (uint32_t i = 0u; i < kMaxUiLoopIter; ++i) {
        checkinWatchdog();
        if ((clock_.nowMs() - asked_at) > kInactivityTimeoutMs) {
            return true;
        }
        if (buttons_.consumeClick(ButtonId::A)) {
            return runCalibration(draft);
        }
        if (buttons_.consumeClick(ButtonId::B)) {
            return false;
        }
        clock_.delayMs(kMenuPollStepMs);
    }
    return true;
}

void UiController::persistSettings(const domain::UserSettings& draft) {
    (void)settings_.updateAndSave(draft);
    const domain::UserSettings saved = settings_.get();
    soil_adc_.setWatchdogThreshold(saved.wateringPointRaw());
}

bool UiController::runSettingsMenu() {
    power_.sensorsPowerDown();
    clock_.delayMs(300u);

    domain::UserSettings draft = settings_.get();
    bool edit_mode = false;
    uint8_t selected = 0u; /* 0=calib, 1=watering_point, 2=plant */
    bool calib_trigger = false;
    bool timed_out = false;
    bool needs_redraw = true;

    uint32_t last_input = clock_.nowMs();

    for (uint32_t iter = 0u; iter < kMaxUiLoopIter; ++iter) {
        checkinWatchdog();
        if ((clock_.nowMs() - last_input) > kInactivityTimeoutMs) {
            persistSettings(draft);
            timed_out = true;
            break;
        }

        if (needs_redraw) {
            renderer_.renderSettingsScreen(selected,
                                           edit_mode,
                                           calib_trigger,
                                           draft.watering_point,
                                           domain::plantProfileAt(draft.plant_index).name);
            renderer_.flush();
            needs_redraw = false;
        }

        if (buttons_.isPressed(ButtonId::A)) {
            if (edit_mode) {
                if (selected == 0u) { calib_trigger = !calib_trigger; }
                else if ((selected == 1u) && (draft.watering_point < domain::UserSettings::kMaxWateringPoint)) { draft.watering_point++; }
                else if ((selected == 2u) && (draft.plant_index < (domain::kNumPlantProfiles - 1u))) { draft.plant_index++; }
            } else if (selected > 0u) {
                selected--;
            }
            last_input = clock_.nowMs();
            needs_redraw = true;
            clock_.delayMs(150u);
        }

        if (buttons_.isPressed(ButtonId::B)) {
            if (edit_mode) {
                if (selected == 0u) { calib_trigger = !calib_trigger; }
                else if ((selected == 1u) && (draft.watering_point > 0u)) { draft.watering_point--; }
                else if ((selected == 2u) && (draft.plant_index > 0u)) { draft.plant_index--; }
            } else if (selected < 2u) {
                selected++;
            }
            last_input = clock_.nowMs();
            needs_redraw = true;
            clock_.delayMs(150u);
        }

        if (buttons_.isPressed(ButtonId::C)) {
            const uint32_t hold_ms = buttons_.measureHoldMs(ButtonId::C, 2000u);
            last_input = clock_.nowMs();
            if (hold_ms >= 1000u) {
                persistSettings(draft);
                buttons_.waitRelease(ButtonId::C);
                clock_.delayMs(50u);
                break;
            } else if (hold_ms > 30u) {
                edit_mode = !edit_mode;
                needs_redraw = true;
                clock_.delayMs(150u);
            }
        }

        if (calib_trigger) {
            const bool calib_timed_out = askCalibration(draft);
            calib_trigger = false;
            edit_mode = false;
            if (calib_timed_out) {
                persistSettings(draft);
                timed_out = true;
                break;
            }
            last_input = clock_.nowMs();
            needs_redraw = true;
        }

        clock_.delayMs(20u);
    }

    power_.sensorsPowerUp();
    return timed_out;
}

} // namespace ui
