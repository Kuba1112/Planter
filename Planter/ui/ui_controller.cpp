/**
 * @file ui_controller.cpp
 * @brief Implementation of @ref ui::UiController.
 */

#include "ui_controller.hpp"
#include <cstdio>
#include <cstring>
#include "buttons.hpp"
#include "cmsis_os.h"
#include "main.h"
#include "plant_profile.hpp"

namespace ui {

namespace {
constexpr uint32_t kMenuPollStepMs = 50u;
constexpr uint32_t kMaxUiLoopIter  = 10000u; /* Bounded upper limit (Power of Ten Rule 2) */
} // namespace

UiController::UiController(DisplayRenderer& renderer,
                           domain::TelemetryStore& telemetry,
                           domain::SettingsStore& settings,
                           domain::PlantStatsTracker& stats,
                           domain::SensorService& sensors,
                           bsp::SoilAdc& soil_adc,
                           bsp::PowerControl& power)
    : renderer_(renderer),
      telemetry_(telemetry),
      settings_(settings),
      stats_(stats),
      sensors_(sensors),
      soil_adc_(soil_adc),
      power_(power) {}

void UiController::showHome() {
    last_watering_phase_ = domain::WateringPhase::Idle;
    renderer_.clear();
    renderer_.drawHomeFrame();
    refreshHome();
}

void UiController::refreshHome() {
    const domain::TelemetrySnapshot snap = telemetry_.snapshot();
    renderer_.printTemp(snap.temp_c_x100, 2u, 2u);
    renderer_.printAirHum(snap.air_hum_pct, 3u, 2u);
    renderer_.printSoilHum(snap.soil_hum_pct, 6u, 2u);
}

void UiController::renderWatering(domain::WateringPhase phase) {
    if (phase != last_watering_phase_) {
        last_watering_phase_ = phase;
        if (phase == domain::WateringPhase::Pumping) {
            renderer_.drawWateringScreen();
        } else if (phase == domain::WateringPhase::Soaking) {
            renderer_.drawSoakingScreen();
        }
    }
    if (phase == domain::WateringPhase::Soaking) {
        const domain::TelemetrySnapshot snap = telemetry_.snapshot();
        renderer_.printSoilHum(snap.soil_hum_pct, 5u, 2u);
    }
}

void UiController::sleep() {
    last_watering_phase_ = domain::WateringPhase::Idle;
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
    renderer_.drawDetailsScreen(volts, cents, snap.battery_pct, hours_ago);

    const uint32_t opened_at = HAL_GetTick();
    for (uint32_t i = 0u; i < kMaxUiLoopIter; ++i) {
        if ((HAL_GetTick() - opened_at) > kInactivityTimeoutMs) {
            renderer_.clear();
            return true;
        }
        if (bsp::Buttons::consumeClick(bsp::ButtonId::A) ||
            bsp::Buttons::consumeClick(bsp::ButtonId::B) ||
            bsp::Buttons::consumeClick(bsp::ButtonId::C)) {
            renderer_.clear();
            return false;
        }
        osDelay(kMenuPollStepMs);
    }
    renderer_.clear();
    return true;
}

bool UiController::runLightLuxScreen() {
    renderer_.clear();
    renderer_.setCursor(1u, 10u); renderer_.printString("Light Sensor");
    renderer_.setCursor(3u, 20u); renderer_.printString("Intensity:");

    uint32_t last_print = 0u;
    const uint32_t opened_at = HAL_GetTick();
    for (uint32_t i = 0u; i < kMaxUiLoopIter; ++i) {
        if ((HAL_GetTick() - opened_at) > kInactivityTimeoutMs) {
            renderer_.clear();
            return true;
        }
        if ((HAL_GetTick() - last_print) > 500u) {
            const domain::TelemetrySnapshot snap = telemetry_.snapshot();
            char buf[24];
            (void)std::snprintf(buf, sizeof(buf), "  %lu lx  ",
                                static_cast<unsigned long>(snap.light_lux));
            renderer_.setCursor(5u, 20u);
            renderer_.printString(buf);
            last_print = HAL_GetTick();
        }
        if (bsp::Buttons::consumeClick(bsp::ButtonId::A) ||
            bsp::Buttons::consumeClick(bsp::ButtonId::B) ||
            bsp::Buttons::consumeClick(bsp::ButtonId::C)) {
            renderer_.clear();
            return false;
        }
        osDelay(kMenuPollStepMs);
    }
    renderer_.clear();
    return true;
}

bool UiController::runDataScreen() {
    const domain::UserSettings cfg = settings_.get();
    const domain::PlantEvaluation eval = stats_.evaluateLastDay(cfg.plant_index);

    renderer_.clear();
    renderer_.setCursor(1u, 10u);
    renderer_.printString("24H Analysis");

    if (!eval.ready) {
        renderer_.setCursor(3u, 2u); renderer_.printString("Wait for first");
        renderer_.setCursor(4u, 2u); renderer_.printString("24h cycle to");
        renderer_.setCursor(5u, 2u); renderer_.printString("see analysis.");
    } else {
        char buf[24];
        (void)std::snprintf(buf, sizeof(buf), "Light:%s", eval.light_status);
        renderer_.setCursor(3u, 0u); renderer_.printString(buf);

        (void)std::snprintf(buf, sizeof(buf), "Temp: %s", eval.temp_status);
        renderer_.setCursor(5u, 0u); renderer_.printString(buf);

        (void)std::snprintf(buf, sizeof(buf), "Hum: %s", eval.hum_status);
        renderer_.setCursor(7u, 0u); renderer_.printString(buf);
    }

    const uint32_t opened_at = HAL_GetTick();
    for (uint32_t i = 0u; i < kMaxUiLoopIter; ++i) {
        if ((HAL_GetTick() - opened_at) > kInactivityTimeoutMs) {
            renderer_.clear();
            return true;
        }
        if (bsp::Buttons::consumeClick(bsp::ButtonId::A) ||
            bsp::Buttons::consumeClick(bsp::ButtonId::B)) {
            renderer_.clear();
            return false;
        }
        if (bsp::Buttons::consumeClick(bsp::ButtonId::C)) {
            return runLightLuxScreen();
        }
        osDelay(kMenuPollStepMs);
    }
    renderer_.clear();
    return true;
}

bool UiController::measureCalibrationStep(const char* prompt_line1, uint16_t& out_raw) {
    renderer_.clear();
    renderer_.setCursor(1u, 10u); renderer_.printString(prompt_line1);
    renderer_.setCursor(2u, 10u); renderer_.printString("sensor measurement");
    renderer_.setCursor(6u, 10u); renderer_.printString("Save -> O button");

    const uint32_t step_start = HAL_GetTick();
    char raw_str[20];
    for (uint32_t i = 0u; i < kMaxUiLoopIter; ++i) {
        if ((HAL_GetTick() - step_start) > kCalibTimeoutMs) {
            return false;
        }
        const uint16_t raw = sensors_.readSoilRaw();
        (void)std::snprintf(raw_str, sizeof(raw_str), "Raw: %4u   ", static_cast<unsigned>(raw));
        renderer_.setCursor(4u, 10u);
        renderer_.printString(raw_str);

        osDelay(80u);
        if (bsp::Buttons::consumeClick(bsp::ButtonId::C)) {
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

    bool ok = measureCalibrationStep("Please, take DRY", dry_raw);
    if (ok) {
        osDelay(200u);
        ok = measureCalibrationStep("Please, take WET", wet_raw);
    }

    soil_adc_.setWatchdogThreshold(old_htr);

    renderer_.clear();
    renderer_.setCursor(4u, 40u); renderer_.printString("Calibration");
    if (ok) {
        draft.calib_max = dry_raw;
        draft.calib_min = wet_raw;
        draft.sanitizeCalibration();
        renderer_.setCursor(5u, 40u); renderer_.printString("complete!");
    } else {
        renderer_.setCursor(5u, 40u); renderer_.printString("cancelled");
    }
    osDelay(2000u);
    return !ok;
}

bool UiController::askCalibration(domain::UserSettings& draft) {
    renderer_.clear();
    renderer_.setCursor(1u, 2u); renderer_.printString("Do you want to");
    renderer_.setCursor(2u, 2u); renderer_.printString("begin calibration?");
    renderer_.setCursor(4u, 2u); renderer_.printString("YES(UP) <-> NO(DOWN)");

    const uint32_t asked_at = HAL_GetTick();
    for (uint32_t i = 0u; i < kMaxUiLoopIter; ++i) {
        if ((HAL_GetTick() - asked_at) > kInactivityTimeoutMs) {
            return true;
        }
        if (bsp::Buttons::consumeClick(bsp::ButtonId::A)) {
            return runCalibration(draft);
        }
        if (bsp::Buttons::consumeClick(bsp::ButtonId::B)) {
            return false;
        }
        osDelay(kMenuPollStepMs);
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
    renderer_.clear();
    osDelay(300u);

    domain::UserSettings draft = settings_.get();
    bool edit_mode = false;
    uint8_t selected = 0u; /* 0=calib, 1=watering_point, 2=plant */
    bool calib_trigger = false;
    bool timed_out = false;

    uint32_t last_refresh = 0u;
    uint32_t last_input = HAL_GetTick();
    char buf[24];

    renderer_.setCursor(1u, 2u);
    renderer_.printString("Settings");

    for (uint32_t iter = 0u; iter < kMaxUiLoopIter; ++iter) {
        if ((HAL_GetTick() - last_input) > kInactivityTimeoutMs) {
            persistSettings(draft);
            timed_out = true;
            break;
        }

        if ((HAL_GetTick() - last_refresh) >= 100u) {
            last_refresh = HAL_GetTick();
            const char c0 = (selected == 0u) ? (edit_mode ? '*' : '>') : ' ';
            const char c1 = (selected == 1u) ? (edit_mode ? '*' : '>') : ' ';
            const char c2 = (selected == 2u) ? (edit_mode ? '*' : '>') : ' ';

            (void)std::snprintf(buf, sizeof(buf), "%c Calibration: %u", c0, calib_trigger ? 1u : 0u);
            renderer_.setCursor(3u, 2u); renderer_.printString(buf);

            (void)std::snprintf(buf, sizeof(buf), "%c Watering point:%3u%%",
                                c1, static_cast<unsigned>(draft.watering_point));
            renderer_.setCursor(5u, 2u); renderer_.printString(buf);

            (void)std::snprintf(buf, sizeof(buf), "%c Plant:%-12s",
                                c2, domain::plantProfileAt(draft.plant_index).name);
            renderer_.setCursor(7u, 2u); renderer_.printString(buf);
        }

        if (bsp::Buttons::isPressed(bsp::ButtonId::A)) {
            if (edit_mode) {
                if (selected == 0u) { calib_trigger = !calib_trigger; }
                else if ((selected == 1u) && (draft.watering_point < domain::UserSettings::kMaxWateringPoint)) { draft.watering_point++; }
                else if ((selected == 2u) && (draft.plant_index < (domain::kNumPlantProfiles - 1u))) { draft.plant_index++; }
            } else if (selected > 0u) {
                selected--;
            }
            last_input = HAL_GetTick();
            osDelay(150u);
        }

        if (bsp::Buttons::isPressed(bsp::ButtonId::B)) {
            if (edit_mode) {
                if (selected == 0u) { calib_trigger = !calib_trigger; }
                else if ((selected == 1u) && (draft.watering_point > 0u)) { draft.watering_point--; }
                else if ((selected == 2u) && (draft.plant_index > 0u)) { draft.plant_index--; }
            } else if (selected < 2u) {
                selected++;
            }
            last_input = HAL_GetTick();
            osDelay(150u);
        }

        if (bsp::Buttons::isPressed(bsp::ButtonId::C)) {
            const uint32_t hold_ms = bsp::Buttons::measureHoldMs(bsp::ButtonId::C, 2000u);
            last_input = HAL_GetTick();
            if (hold_ms >= 1000u) {
                persistSettings(draft);
                bsp::Buttons::waitRelease(bsp::ButtonId::C);
                osDelay(50u);
                break;
            } else if (hold_ms > 30u) {
                edit_mode = !edit_mode;
                osDelay(150u);
            }
        }

        if (calib_trigger) {
            const bool calib_timed_out = askCalibration(draft);
            calib_trigger = false;
            if (calib_timed_out) {
                persistSettings(draft);
                timed_out = true;
                break;
            }
            last_input = HAL_GetTick();
            renderer_.clear();
            renderer_.setCursor(1u, 10u);
            renderer_.printString("Settings");
        }

        osDelay(20u);
    }

    renderer_.clear();
    power_.sensorsPowerUp();
    return timed_out;
}

} // namespace ui
