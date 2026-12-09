/**
 * @file ui_controller.hpp
 * @brief Sole owner of OLED UI screens, interactive menus, and calibration workflow.
 */

#ifndef PLANTER_UI_UI_CONTROLLER_HPP_
#define PLANTER_UI_UI_CONTROLLER_HPP_

#include <cstdint>
#include "display_renderer.hpp"
#include "plant_stats.hpp"
#include "power_control.hpp"
#include "sensor_service.hpp"
#include "settings.hpp"
#include "soil_adc.hpp"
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

    UiController(DisplayRenderer& renderer,
                 domain::TelemetryStore& telemetry,
                 domain::SettingsStore& settings,
                 domain::PlantStatsTracker& stats,
                 domain::SensorService& sensors,
                 bsp::SoilAdc& soil_adc,
                 bsp::PowerControl& power);

    /** @brief Draw the initial Home screen frame. */
    void showHome();

    /** @brief Refresh live telemetry values on the Home screen. */
    void refreshHome();

    /** @brief Render the active watering/soaking view (called while watering is active). */
    void renderWatering(domain::WateringPhase phase);

    /** @brief Put the OLED panel into sleep mode. */
    void sleep();

    /** @brief Wake the OLED panel and redraw the Home screen. */
    void wakeup();

    /**
     * @brief Run the Details screen until button press or inactivity timeout.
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
    bool runLightLuxScreen();
    bool askCalibration(domain::UserSettings& draft);
    bool runCalibration(domain::UserSettings& draft);
    bool measureCalibrationStep(const char* prompt_line1, uint16_t& out_raw);
    void persistSettings(const domain::UserSettings& draft);

    DisplayRenderer& renderer_;
    domain::TelemetryStore& telemetry_;
    domain::SettingsStore& settings_;
    domain::PlantStatsTracker& stats_;
    domain::SensorService& sensors_;
    bsp::SoilAdc& soil_adc_;
    bsp::PowerControl& power_;
    domain::WateringPhase last_watering_phase_{domain::WateringPhase::Idle};
};

} // namespace ui

#endif /* PLANTER_UI_UI_CONTROLLER_HPP_ */
