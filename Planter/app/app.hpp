/**
 * @file app.hpp
 * @brief Statically composed root application owning all drivers, services, UI, and RTOS tasks.
 */

#ifndef PLANTER_APP_APP_HPP_
#define PLANTER_APP_APP_HPP_

#include <cstdint>
#include "battery_adc.hpp"
#include "ble_uart.hpp"
#include "buttons.hpp"
#include "bthome_service.hpp"
#include "cmsis_os.h"
#include "display_renderer.hpp"
#include "flash_storage.hpp"
#include "main.h"
#include "mutex.hpp"
#include "plant_stats.hpp"
#include "power_control.hpp"
#include "pump_actuator.hpp"
#include "sensor_service.hpp"
#include "settings.hpp"
#include "sh1106_adapter.h"
#include "sh1106_proxy.h"
#include "sht4x_adapter.h"
#include "sht4x_proxy.h"
#include "soil_adc.hpp"
#include "stm32_clock.hpp"
#include "stm32_i2c_bus.hpp"
#include "stm32_watchdog.hpp"
#include "system_coordinator.hpp"
#include "task_flags.hpp"
#include "task_watchdog.hpp"
#include "telemetry_store.hpp"
#include "tsl25911_adapter.h"
#include "tsl25911_proxy.h"
#include "ui_controller.hpp"
#include "watering_controller.hpp"

namespace app {

/**
 * @brief Application composition root (zero heap allocation; all modules statically owned).
 */
class App {
public:
    App(I2C_HandleTypeDef* hi2c,
        ADC_HandleTypeDef* hadc,
        RTC_HandleTypeDef* hrtc,
        TIM_HandleTypeDef* htim_pump,
        UART_HandleTypeDef* huart_ble);

    App(const App&) = delete;
    App& operator=(const App&) = delete;

    /** @brief Early pre-RTOS hardware initialization (unused pins to analog). */
    void earlyInit();

    /** @brief Create RTOS mutexes and bind thread handles (call after osKernelInitialize). */
    void initRtos(osThreadId_t gui_thread,
                  osThreadId_t watering_thread,
                  osThreadId_t ble_thread);

    /** @brief Periodic sensors, 24h stats, sleep/STOP, and watering trigger task body
     *         (also performs one-shot boot initialization before entering the loop). */
    void runSensorsTask();

    /** @brief Sole display owner: Home refresh, interactive menus, watering UI, sleep/wakeup. */
    void runGuiTask();

    /** @brief Watering procedure task body. */
    void runWateringTask();

    /** @brief Periodic awake BTHome telemetry broadcast task body. */
    void runBleTask();

    /** @brief ISR-safe EXTI button callback. */
    void onButtonIrq(uint16_t gpio_pin);

    /** @brief ISR-safe ADC analog watchdog callback. */
    void onAdcWatchdogIrq();

    /** @brief ISR-safe UART RX completion hook for interrupt-driven BLE bridge reception. */
    void onUartRxComplete();

    /** @brief ISR-safe UART error hook to wake waiting BLE bridge transaction immediately. */
    void onUartError();

private:
    void runInitSequence();
    static uint32_t activityTimeAfterScreen(bool timed_out);
    static bool shouldEnterStop(void* ctx);
    static bool reinitAirSensor(void* ctx);
    static bool reinitLightSensor(void* ctx);
    static ui::DiagnosticsInfo readDiagnostics(void* ctx);

    /* RTOS synchronization primitives */
    rtos::Mutex i2c_mutex_{};
    rtos::Mutex adc_mutex_{};
    rtos::Mutex settings_mutex_{};
    rtos::Mutex telemetry_mutex_{};
    rtos::Mutex stats_mutex_{};
    rtos::Mutex ble_tx_mutex_{};
    rtos::Mutex ble_counter_mutex_{};
    rtos::Mutex watchdog_mutex_{};

    /* Typed thread flags */
    rtos::ThreadFlags<rtos::GuiFlag> gui_flags_{};
    rtos::ThreadFlags<rtos::WateringFlag> watering_flags_{};
    rtos::ThreadFlags<rtos::BleFlag> ble_flags_{};

    /* BSP layer */
    bsp::Stm32I2cBus i2c_bus_;
    bsp::PowerControl power_;
    bsp::SoilAdc soil_adc_;
    bsp::BatteryAdc battery_adc_;
    bsp::PumpActuator pump_;
    bsp::FlashStorage flash_{};
    bsp::BleUart ble_uart_;
    bsp::Stm32Buttons buttons_{};
    bsp::Stm32Clock clock_{};
    bsp::Stm32Watchdog hw_watchdog_{};

    /* C Driver layer (Hardware Proxies + Virtual API Adapters) */
    struct sht4x_proxy sht4x_proxy_{};
    struct sht4x_adapter sht4x_adapter_{};
    struct tsl25911_proxy tsl25911_proxy_{};
    struct tsl25911_adapter tsl25911_adapter_{};
    struct sh1106_proxy sh1106_proxy_{};
    struct sh1106_adapter sh1106_adapter_{};

    /* Domain layer */
    domain::SettingsStore settings_;
    domain::TelemetryStore telemetry_;
    domain::PlantStatsTracker stats_;
    domain::SensorService sensors_;
    domain::TaskWatchdog watchdog_;
    domain::WateringController watering_;
    domain::BthomeService bthome_;

    /* UI layer */
    ui::DisplayRenderer renderer_;
    ui::UiController ui_;

    /* Application state coordinator */
    SystemCoordinator coordinator_{};
    volatile bool initialized_{false};
};

} // namespace app

#endif /* PLANTER_APP_APP_HPP_ */
