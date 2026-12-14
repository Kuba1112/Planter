/**
 * @file app.cpp
 * @brief Implementation of @ref app::App (composition root and RTOS task loops).
 */

#include "app.hpp"
#include <array>
#include <cstring>
#include "ble_bridge_protocol.h"
#include "bthome_secrets.h"
#include "factory_data.hpp"
#include "fw_info.hpp"
#include "safety_failsafe.h"

namespace app {

namespace {
constexpr uint32_t kDayPeriodS       = 86400u;
constexpr uint32_t kSamplePeriodS    = 600u;
constexpr uint32_t kSleepCycleS      = 15u;
constexpr uint32_t kAwakePollMs      = 2000u;
constexpr uint32_t kBleBroadcastMs   = 15000u;

constexpr std::array<uint8_t, 16> kBindkey   = BTHOME_BINDKEY_BYTES;
constexpr std::array<uint8_t, 6>  kDeviceMac = {0xE8u, 0xE1u, 0xE2u, 0x01u, 0x02u, 0x03u};
} // namespace

App::App(I2C_HandleTypeDef* hi2c,
         ADC_HandleTypeDef* hadc,
         RTC_HandleTypeDef* hrtc,
         TIM_HandleTypeDef* htim_pump,
         UART_HandleTypeDef* huart_ble)
    : i2c_bus_(hi2c, i2c_mutex_),
      power_(hrtc, hadc, SENSOR_POWER_GPIO_Port, SENSOR_POWER_Pin),
      soil_adc_(hadc, power_, adc_mutex_),
      battery_adc_(hadc, adc_mutex_),
      pump_(htim_pump, TIM_CHANNEL_4),
      ble_uart_(huart_ble, hrtc, ble_tx_mutex_),
      settings_(flash_, settings_mutex_),
      telemetry_(telemetry_mutex_),
      stats_(stats_mutex_),
      sensors_(sht4x_adapter_as_air_sensor(&sht4x_adapter_),
               tsl25911_adapter_as_light_sensor(&tsl25911_adapter_),
               soil_adc_,
               battery_adc_,
               settings_,
               telemetry_,
               clock_),
      watchdog_(hw_watchdog_, clock_, watchdog_mutex_),
      watering_(pump_, sensors_, settings_, telemetry_, power_, clock_, &watchdog_),
      bthome_(ble_uart_, settings_, ble_counter_mutex_, kBindkey, kDeviceMac),
      renderer_(sh1106_adapter_as_display(&sh1106_adapter_)),
      ui_(renderer_, telemetry_, settings_, stats_, sensors_, soil_adc_, power_, buttons_, clock_, &watchdog_) {}

void App::earlyInit() {
    Safety_InitPvd();
    power_.configureUnusedPins();
    (void)power_.calibrateLsiRtc();
}

void App::initRtos(osThreadId_t gui_thread,
                   osThreadId_t watering_thread,
                   osThreadId_t ble_thread) {
    (void)i2c_mutex_.init();
    (void)adc_mutex_.init();
    (void)settings_mutex_.init();
    (void)telemetry_mutex_.init();
    (void)stats_mutex_.init();
    (void)ble_tx_mutex_.init();
    (void)ble_counter_mutex_.init();
    (void)watchdog_mutex_.init();

    gui_flags_.bind(gui_thread);
    watering_flags_.bind(watering_thread);
    ble_flags_.bind(ble_thread);
}

void App::runInitSequence() {
    osDelay(50u);

    /* 1. Load persistent settings & configure ADC watchdog */
    settings_.load(power_.rtcCounter());
    const domain::UserSettings cfg = settings_.get();
    soil_adc_.setWatchdogThreshold(cfg.wateringPointRaw());

    /* 2. Configure C Hardware Proxies & Virtual API Adapters */
    struct i2c_bus* bus = i2c_bus_.asI2cBus();

    (void)sh1106_proxy_init(&sh1106_proxy_);
    (void)sh1106_proxy_configure(&sh1106_proxy_, bus, SH1106_DEFAULT_I2C_ADDR);
    (void)sh1106_adapter_init(&sh1106_adapter_, &sh1106_proxy_);

    (void)sht4x_proxy_init(&sht4x_proxy_);
    (void)sht4x_proxy_configure(&sht4x_proxy_, bus, SHT4X_DEFAULT_I2C_ADDR, SHT4X_PRECISION_HIGH);
    osDelay(SHT4X_RESET_DELAY_MS);
    (void)sht4x_adapter_init(&sht4x_adapter_, &sht4x_proxy_);

    (void)tsl25911_proxy_init(&tsl25911_proxy_);
    const struct tsl25911_config tsl_cfg = {
        TSL25911_DEFAULT_I2C_ADDR,
        TSL25911_GAIN_MEDIUM,
        TSL25911_INT_100MS
    };
    (void)tsl25911_proxy_configure(&tsl25911_proxy_, bus, &tsl_cfg);
    (void)tsl25911_adapter_init(&tsl25911_adapter_, &tsl25911_proxy_);

    sensors_.setAirReinitCallback(&App::reinitAirSensor, this);
    sensors_.setLightReinitCallback(&App::reinitLightSensor, this);
    ui_.setDiagnosticsProvider(&App::readDiagnostics, this);

    /* 3. Load write-once FACTORY partition (0x0800F400) before starting BLE */
    bsp::FactoryRecord factory_rec{};
    const bsp::FactoryDataReader factory_reader{};
    bool provisioned = false;
    if (factory_reader.load(factory_rec)) {
        std::array<uint8_t, 16> factory_key{};
        std::memcpy(factory_key.data(), factory_rec.bthome_bindkey, factory_key.size());
        bthome_.setBindkey(factory_key);
        if (ble_bridge_mac_is_valid_static_random(factory_rec.device_mac) != 0) {
            std::array<uint8_t, 6> factory_mac{};
            std::memcpy(factory_mac.data(), factory_rec.device_mac, factory_mac.size());
            bthome_.setDeviceMac(factory_mac);
        }
        bthome_.setEnabled(true);
        provisioned = true;
    } else {
#ifdef DEBUG
        /* Development convenience: fall back to .env bindkey when FACTORY page is blank. */
        bthome_.setEnabled(true);
        provisioned = true;
#else
        /* Production safety: never broadcast with shared dev key on unprovisioned Release units. */
        bthome_.setEnabled(false);
        provisioned = false;
#endif
    }

    /* 4. Initialize BLE, calibrate ADC once (keeping soil rail off while idle), sample battery, start IWDG */
    bthome_.init();
    power_.sensorsPowerUp();
    power_.sensorsPowerDown();
    (void)sensors_.sampleBattery();
    watering_.evaluateBatteryState(telemetry_.snapshot().battery_centi_v);

    if (!provisioned) {
        renderer_.renderMessageScreen("Unprovisioned", "FACTORY missing", "Run provision.py");
        renderer_.flush();
    } else if (watering_.fault() != domain::WateringFault::None) {
        ui_.renderWateringFault(watering_.fault());
    } else {
        ui_.showHome();
    }

    watchdog_.setTaskRequired(domain::WatchdogTask::Sensors, true);
    watchdog_.setTaskRequired(domain::WatchdogTask::Gui, true);
    watchdog_.setTaskRequired(domain::WatchdogTask::Ble, true);
    hw_watchdog_.start();

    (void)coordinator_.wakeFromSleep();
    initialized_ = true;
    (void)osThreadSetPriority(osThreadGetId(), osPriorityNormal);
}

void App::runSensorsTask() {
    runInitSequence();
    uint32_t last_10m_rtc = power_.rtcCounter();
    uint32_t start_24h_rtc = last_10m_rtc;

    for (;;) {
        const uint32_t now_rtc = power_.rtcCounter();

        if ((now_rtc - start_24h_rtc) >= kDayPeriodS) {
            stats_.finishDayCycle();
            start_24h_rtc = now_rtc;
        }

        if ((now_rtc - last_10m_rtc) >= kSamplePeriodS) {
            if (coordinator_.isSleeping()) {
                (void)sensors_.sampleAir();
                (void)sensors_.sampleLightSingle();
            }
            const domain::TelemetrySnapshot snap = telemetry_.snapshot();
            const domain::UserSettings cfg = settings_.get();
            const int32_t temp_arg = snap.air_valid ? snap.temp_c_x100 : -99999;
            const uint8_t hum_arg = snap.air_valid ? snap.air_hum_pct : 255u;
            const uint32_t lux_arg = snap.light_valid ? snap.light_lux : 0xFFFFFFFFu;
            stats_.recordSample(cfg.plant_index, temp_arg, hum_arg, lux_arg);
            last_10m_rtc = now_rtc;
        }

        if (coordinator_.isAwake()) {
            (void)sensors_.sampleAir();
            (void)sensors_.sampleLightMedian();

            if (!coordinator_.isWatering()) {
                const uint8_t soil_pct = sensors_.sampleSoil();
                const domain::UserSettings cfg = settings_.get();
                if ((soil_pct <= cfg.watering_point) && watering_.canStartWatering()) {
                    watering_flags_.set(rtos::WateringFlag::Start);
                }
            }
            watchdog_.checkin(domain::WatchdogTask::Sensors);
            (void)watchdog_.evaluateAndKick();
            osDelay(kAwakePollMs);
        } else {
            watchdog_.setTaskRequired(domain::WatchdogTask::Gui, false);
            watchdog_.setTaskRequired(domain::WatchdogTask::Ble, false);

            const uint8_t soil_pct = sensors_.sampleSoil();
            (void)sensors_.sampleBattery();
            const domain::TelemetrySnapshot snap = telemetry_.snapshot();
            watering_.evaluateBatteryState(snap.battery_centi_v);
            (void)bthome_.sendTelemetry(snap);

            const domain::UserSettings cfg = settings_.get();
            if ((soil_pct <= cfg.watering_point) && watering_.canStartWatering()) {
                (void)coordinator_.wakeFromSleep();
                watchdog_.setTaskRequired(domain::WatchdogTask::Gui, true);
                watchdog_.setTaskRequired(domain::WatchdogTask::Ble, true);
                gui_flags_.set(rtos::GuiFlag::Wakeup);
                watering_flags_.set(rtos::WateringFlag::Start);
                watchdog_.kickForSleepBoundary();
                osDelay(100u);
            } else {
                watchdog_.kickForSleepBoundary();
                (void)power_.enterStopMode(kSleepCycleS, &App::shouldEnterStop, this);
                watchdog_.kickForSleepBoundary();
            }
        }
    }
}

uint32_t App::activityTimeAfterScreen(bool timed_out) {
    if (timed_out) {
        return HAL_GetTick() - ui::UiController::kInactivityTimeoutMs - 1u;
    }
    return HAL_GetTick();
}

bool App::shouldEnterStop(void* ctx) {
    const auto* self = static_cast<const App*>(ctx);
    return (self != nullptr) && self->coordinator_.isSleeping();
}

bool App::reinitAirSensor(void* ctx) {
    auto* self = static_cast<App*>(ctx);
    if (self == nullptr) {
        return false;
    }
    const driver_status_t rc = sht4x_proxy_configure(
        &self->sht4x_proxy_, self->i2c_bus_.asI2cBus(), SHT4X_DEFAULT_I2C_ADDR, SHT4X_PRECISION_HIGH);
    if (rc == DRIVER_STATUS_OK) {
        osDelay(SHT4X_RESET_DELAY_MS);
        return true;
    }
    return false;
}

bool App::reinitLightSensor(void* ctx) {
    auto* self = static_cast<App*>(ctx);
    if (self == nullptr) {
        return false;
    }
    const struct tsl25911_config tsl_cfg = {
        TSL25911_DEFAULT_I2C_ADDR,
        TSL25911_GAIN_MEDIUM,
        TSL25911_INT_100MS
    };
    return tsl25911_proxy_configure(&self->tsl25911_proxy_, self->i2c_bus_.asI2cBus(), &tsl_cfg) == DRIVER_STATUS_OK;
}

ui::DiagnosticsInfo App::readDiagnostics(void* ctx) {
    const auto* self = static_cast<const App*>(ctx);
    const safety_fault_record_t* rec = Safety_GetFaultRecord();

    ui::DiagnosticsInfo info{};
    info.fw_version = kFwHeader.version_str;
    info.last_reset = Safety_ResetReasonLabel(rec);
    info.reset_count = (rec != nullptr) ? rec->reset_count : 0u;
    info.last_fault_pc = (rec != nullptr) ? rec->last_pc : 0u;
    if (self != nullptr) {
        info.i2c_recoveries = self->i2c_bus_.recoveryCount();
        info.i2c_errors = self->i2c_bus_.errorCount();
    }
    return info;
}

void App::runGuiTask() {
    while (!initialized_) {
        osDelay(20u);
    }
    rtos::ThreadFlags<rtos::GuiFlag>::clear(rtos::toMask(rtos::GuiFlag::All));

    uint32_t last_activity = HAL_GetTick();
    bool was_watering = false;

    for (;;) {
        if (coordinator_.isAwake()) {
            watchdog_.checkin(domain::WatchdogTask::Gui);
            const uint32_t flags = rtos::ThreadFlags<rtos::GuiFlag>::waitAny(
                rtos::toMask(rtos::GuiFlag::All), 500u);

            if (flags != 0u) {
                if (!coordinator_.isWatering()) {
                    if ((flags & rtos::toMask(rtos::GuiFlag::Settings)) != 0u) {
                        const bool timed_out = ui_.runSettingsMenu();
                        if (!timed_out) {
                            watering_.clearFault();
                        }
                        ui_.showHome();
                        rtos::ThreadFlags<rtos::GuiFlag>::clear(rtos::toMask(rtos::GuiFlag::All));
                        last_activity = activityTimeAfterScreen(timed_out);
                    } else if ((flags & rtos::toMask(rtos::GuiFlag::Details)) != 0u) {
                        const bool timed_out = ui_.runDetailsScreen();
                        ui_.showHome();
                        rtos::ThreadFlags<rtos::GuiFlag>::clear(rtos::toMask(rtos::GuiFlag::All));
                        last_activity = activityTimeAfterScreen(timed_out);
                    } else if ((flags & rtos::toMask(rtos::GuiFlag::Data)) != 0u) {
                        const bool timed_out = ui_.runDataScreen();
                        ui_.showHome();
                        rtos::ThreadFlags<rtos::GuiFlag>::clear(rtos::toMask(rtos::GuiFlag::All));
                        last_activity = activityTimeAfterScreen(timed_out);
                    }
                } else {
                    rtos::ThreadFlags<rtos::GuiFlag>::clear(rtos::toMask(rtos::GuiFlag::All));
                }
            }

            if (coordinator_.isWatering()) {
                was_watering = true;
                ui_.renderWatering(watering_.phase());
                last_activity = HAL_GetTick();
            } else {
                const domain::WateringFault active_fault = watering_.fault();
                if (active_fault != domain::WateringFault::None) {
                    was_watering = false;
                    ui_.renderWateringFault(active_fault);
                } else if (was_watering) {
                    was_watering = false;
                    ui_.showHome();
                } else {
                    ui_.refreshHome();
                }

                if ((HAL_GetTick() - last_activity) > ui::UiController::kInactivityTimeoutMs) {
                    if (coordinator_.enterSleep()) {
                        ui_.sleep();
                    }
                }
            }
        } else {
            const uint32_t flags = rtos::ThreadFlags<rtos::GuiFlag>::waitAny(
                rtos::toMask(rtos::GuiFlag::Wakeup), osWaitForever);
            if (flags != 0u) {
                (void)coordinator_.wakeFromSleep();
                watchdog_.setTaskRequired(domain::WatchdogTask::Gui, true);
                watchdog_.setTaskRequired(domain::WatchdogTask::Ble, true);
                ui_.wakeup();
                last_activity = HAL_GetTick();
                rtos::ThreadFlags<rtos::GuiFlag>::clear(rtos::toMask(rtos::GuiFlag::All));
                osDelay(200u);
            }
        }
    }
}

void App::runWateringTask() {
    for (;;) {
        const uint32_t flags = rtos::ThreadFlags<rtos::WateringFlag>::waitAny(
            rtos::toMask(rtos::WateringFlag::Start), osWaitForever);

        if (flags != 0u) {
            if (coordinator_.isSleeping()) {
                power_.sensorsPowerUp();
                gui_flags_.set(rtos::GuiFlag::Wakeup);
            }

            coordinator_.beginWatering();
            watchdog_.setTaskRequired(domain::WatchdogTask::Watering, true);
            watering_.runProcedure();
            watchdog_.setTaskRequired(domain::WatchdogTask::Watering, false);
            coordinator_.endWatering();

            rtos::ThreadFlags<rtos::WateringFlag>::clear(rtos::toMask(rtos::WateringFlag::Start));
        }
    }
}

void App::runBleTask() {
    while (!initialized_) {
        osDelay(20u);
    }
    osDelay(250u);
    for (;;) {
        (void)rtos::ThreadFlags<rtos::BleFlag>::waitAny(
            rtos::toMask(rtos::BleFlag::Send), kBleBroadcastMs);

        if (coordinator_.isAwake() && !coordinator_.isWatering()) {
            watchdog_.checkin(domain::WatchdogTask::Ble);
            (void)sensors_.sampleBattery();
            const domain::TelemetrySnapshot snap = telemetry_.snapshot();
            watering_.evaluateBatteryState(snap.battery_centi_v);
            (void)bthome_.sendTelemetry(snap);
        }
    }
}

void App::onButtonIrq(uint16_t gpio_pin) {
    bool woke_from_sleep = false;
    if (!coordinator_.acceptButtonIrq(HAL_GetTick(), woke_from_sleep)) {
        return;
    }
    if (woke_from_sleep) {
        gui_flags_.set(rtos::GuiFlag::Wakeup);
        return;
    }

    if (gpio_pin == BUTTON_C_Pin) {
        gui_flags_.set(rtos::GuiFlag::Settings);
    } else if (gpio_pin == BUTTON_B_Pin) {
        gui_flags_.set(rtos::GuiFlag::Details);
    } else if (gpio_pin == BUTTON_A_Pin) {
        gui_flags_.set(rtos::GuiFlag::Data);
    }
}

void App::onAdcWatchdogIrq() {
    watering_flags_.set(rtos::WateringFlag::Start);
}

void App::onUartRxComplete() {
    ble_uart_.onRxCompleteFromIsr();
}

void App::onUartError() {
    ble_uart_.onRxErrorFromIsr();
}

} // namespace app
