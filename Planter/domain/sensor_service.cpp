/**
 * @file sensor_service.cpp
 * @brief Implementation of @ref domain::SensorService with error tracking and lazy re-init.
 */

#include "sensor_service.hpp"
#include <array>

namespace domain {

SensorService::SensorService(struct air_sensor* air,
                             struct light_sensor* light,
                             ports::ISoilAdc& soil_adc,
                             ports::IBatteryAdc& battery_adc,
                             const SettingsStore& settings,
                             TelemetryStore& telemetry,
                             ports::ISystemClock& clock)
    : air_(air),
      light_(light),
      soil_adc_(soil_adc),
      battery_adc_(battery_adc),
      settings_(settings),
      telemetry_(telemetry),
      clock_(clock) {}

void SensorService::setAirReinitCallback(ReinitFn fn, void* ctx) {
    air_reinit_fn_ = fn;
    air_reinit_ctx_ = ctx;
}

void SensorService::setLightReinitCallback(ReinitFn fn, void* ctx) {
    light_reinit_fn_ = fn;
    light_reinit_ctx_ = ctx;
}

void SensorService::onAirError() {
    if (air_err_streak_ < 0xFFu) {
        ++air_err_streak_;
    }
    if (air_err_streak_ >= kMaxConsecutiveErrors) {
        telemetry_.invalidateAir();
        if (air_reinit_fn_ != nullptr) {
            if (air_reinit_fn_(air_reinit_ctx_)) {
                air_err_streak_ = 0u;
            }
        }
    }
}

void SensorService::onLightError() {
    if (light_err_streak_ < 0xFFu) {
        ++light_err_streak_;
    }
    if (light_err_streak_ >= kMaxConsecutiveErrors) {
        telemetry_.invalidateLight();
        if (light_reinit_fn_ != nullptr) {
            if (light_reinit_fn_(light_reinit_ctx_)) {
                light_err_streak_ = 0u;
            }
        }
    }
}

uint32_t SensorService::median3(uint32_t a, uint32_t b, uint32_t c) {
    if (a > b) { const uint32_t t = a; a = b; b = t; }
    if (b > c) { const uint32_t t = b; b = c; c = t; }
    if (a > b) { const uint32_t t = a; a = b; b = t; }
    return b;
}

bool SensorService::sampleAir() {
    uint32_t wait_ms = 0u;
    if (air_sensor_start(air_, &wait_ms) != DRIVER_STATUS_OK) {
        onAirError();
        return false;
    }
    if (wait_ms > 0u) {
        clock_.delayMs(wait_ms);
    }

    struct air_sensor_data data{};
    if (air_sensor_read(air_, &data) != DRIVER_STATUS_OK) {
        onAirError();
        return false;
    }

    air_err_streak_ = 0u;
    telemetry_.updateAir(data.temperature_c_x100, data.humidity_pct);
    return true;
}

bool SensorService::sampleLightMedian() {
    std::array<uint32_t, 3> samples{};

    for (size_t i = 0u; i < samples.size(); ++i) {
        uint32_t wait_ms = 0u;
        if (light_sensor_start(light_, &wait_ms) != DRIVER_STATUS_OK) {
            onLightError();
            return false;
        }
        if (wait_ms > 0u) {
            clock_.delayMs(wait_ms);
        }

        struct light_sensor_data data{};
        if (light_sensor_read(light_, &data) != DRIVER_STATUS_OK) {
            onLightError();
            return false;
        }
        samples[i] = data.lux;
    }

    light_err_streak_ = 0u;
    telemetry_.updateLight(median3(samples[0], samples[1], samples[2]));
    return true;
}

bool SensorService::sampleLightSingle() {
    uint32_t wait_ms = 0u;
    if (light_sensor_start(light_, &wait_ms) != DRIVER_STATUS_OK) {
        onLightError();
        return false;
    }
    if (wait_ms > 0u) {
        clock_.delayMs(wait_ms);
    }

    struct light_sensor_data data{};
    if (light_sensor_read(light_, &data) != DRIVER_STATUS_OK) {
        onLightError();
        return false;
    }

    light_err_streak_ = 0u;
    telemetry_.updateLight(data.lux);
    return true;
}

uint8_t SensorService::sampleSoil() {
    const uint16_t raw = soil_adc_.readRawFiltered();
    const UserSettings cfg = settings_.get();
    const uint8_t pct = cfg.rawToMoisturePercent(raw);
    telemetry_.updateSoil(raw, pct);
    return pct;
}

uint16_t SensorService::readSoilRaw() {
    return soil_adc_.readRawFiltered();
}

uint8_t SensorService::sampleBattery() {
    const uint16_t centi_v = battery_adc_.readVoltageCentiV();
    if (centi_v == 0u) {
        telemetry_.updateBattery(0u, 0u);
        return 0u;
    }

    if (!battery_ema_init_ ||
        (centi_v >= static_cast<uint16_t>(battery_ema_cv_ + kBatteryChargeJumpCentiV))) {
        battery_ema_cv_ = centi_v;
        battery_reported_pct_ = battery_adc_.voltageToPercent(battery_ema_cv_);
        battery_ema_init_ = true;
    } else {
        /* Integer EMA (alpha = 1/4) smooths multi-minute LiPo relaxation & +/-10 mV noise. */
        battery_ema_cv_ = static_cast<uint16_t>((3u * battery_ema_cv_ + centi_v + 2u) / 4u);
        const uint8_t candidate_pct = battery_adc_.voltageToPercent(battery_ema_cv_);
        const uint8_t diff = (candidate_pct >= battery_reported_pct_)
                                 ? static_cast<uint8_t>(candidate_pct - battery_reported_pct_)
                                 : static_cast<uint8_t>(battery_reported_pct_ - candidate_pct);
        if ((diff >= kBatterySocHysteresisPct) || (candidate_pct == 0u) || (candidate_pct == 100u)) {
            battery_reported_pct_ = candidate_pct;
        }
    }

    /* Publish fast raw centi_v (for pump safety lockout) alongside stabilized SoC %. */
    telemetry_.updateBattery(centi_v, battery_reported_pct_);
    return battery_reported_pct_;
}

} // namespace domain
