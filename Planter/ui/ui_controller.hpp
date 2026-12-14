/**
 * @file ui_controller.hpp
 * @brief Sole owner of OLED UI screens, interactive menus, and calibration workflow.
 */

#ifndef PLANTER_UI_UI_CONTROLLER_HPP_
#define PLANTER_UI_UI_CONTROLLER_HPP_

#include <cstdint>
#include "display_renderer.hpp"
#include "plant_stats.hpp"
#include "ports/i_buttons.hpp"
#include "ports/i_power_control.hpp"
#include "ports/i_soil_adc.hpp"
#include "ports/i_system_clock.hpp"
#include "sensor_service.hpp"
#include "settings.hpp"
#include "task_watchdog.hpp"
#include "telemetry_store.hpp"
#include "watering_controller.hpp"

namespace ui {

/**
 * @brief Coordinates all display screens (Home, Details, Data/Lux, Settings, Watering, Sleep).
 */
class UiController {
public:
    static constexpr uint32_t kInactivityTimeoutMs = 20000u;
    static constexpr uint32_t kCalibTimeoutMs      = 120000u;

    using DiagnosticsProvider = DiagnosticsInfo (*)(void* ctx);

    UiController(DisplayRenderer& renderer,
                 domain::TelemetryStore& telemetry,
                 domain::SettingsStore& settings,
                 domain::PlantStatsTracker& stats,
                 domain::SensorService& sensors,
                 domain::ports::ISoilAdc& soil_adc,
                 domain::ports::IPowerControl& power,
                 domain::ports::IButtons& buttons,
                 domain::ports::ISystemClock& clock,
                 domain::TaskWatchdog* watchdog = nullptr);

    /** @brief Register optional callback supplying FW version, reset reason, and I2C counters. */
    void setDiagnosticsProvider(DiagnosticsProvider provider, void* ctx);

    /** @brief Draw the initial Home screen frame. */
    void showHome();

    /** @brief Refresh live telemetry values on the Home screen. */
    void refreshHome();

    /** @brief Render the active watering/soaking view (called while watering is active). */
    void renderWatering(domain::WateringPhase phase);

    /** @brief Render a watering safety alert screen (Low Battery / No Water / Sensor Error). */
    void renderWateringFault(domain::WateringFault fault);

    /** @brief Put the OLED panel into sleep mode. */
    void sleep();

    /** @brief Wake the OLED panel and redraw the Home screen. */
    void wakeup();

    /**
     * @brief Run the Details screen (Button C opens Diagnostics screen; A/B exit to Home).
     * @return true if exited due to inactivity timeout, false on button press.
     */
    bool runDetailsScreen();

    /**
     * @brief Run the 24h Analysis screen (Button C opens live Light Lux screen).
     * @return true if exited due to inactivity timeout, false on button press.
     */
    bool runDataScreen();

    /**
     * @brief Run the interactive Settings menu (Calibration, Watering point, Plant profile).
     * @return true if exited due to inactivity timeout, false on Button C hold.
     */
    bool runSettingsMenu();

private:
    bool runDiagnosticsScreen();
    bool runLightLuxScreen();
    bool askCalibration(domain::UserSettings& draft);
    bool runCalibration(domain::UserSettings& draft);
    bool measureCalibrationStep(const char* prompt_line1, uint16_t& out_raw);
    void persistSettings(const domain::UserSettings& draft);
    void checkinWatchdog();

    DisplayRenderer& renderer_;
    domain::TelemetryStore& telemetry_;
    domain::SettingsStore& settings_;
    domain::PlantStatsTracker& stats_;
    domain::SensorService& sensors_;
    domain::ports::ISoilAdc& soil_adc_;
    domain::ports::IPowerControl& power_;
    domain::ports::IButtons& buttons_;
    domain::ports::ISystemClock& clock_;
    domain::TaskWatchdog* watchdog_;
    DiagnosticsProvider diagnostics_provider_{nullptr};
    void* diagnostics_ctx_{nullptr};
    domain::WateringPhase last_watering_phase_{domain::WateringPhase::Idle};

    struct HomeCache {
        bool valid{false};
        uint8_t plant_index{0u};
        uint8_t battery_pct{0u};
        int32_t temp_c_x100{0};
        uint8_t air_hum_pct{0u};
        uint8_t soil_hum_pct{0u};
        uint8_t watering_point{0u};
    } home_cache_{};
};

} // namespace ui

#endif /* PLANTER_UI_UI_CONTROLLER_HPP_ */
