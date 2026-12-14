/**
 * @file soil_adc.cpp
 * @brief Implementation of @ref bsp::SoilAdc.
 */

#include "soil_adc.hpp"
#include "cmsis_os.h"

namespace bsp {

namespace {
constexpr uint8_t kSoilSampleCount = 16u;
constexpr uint32_t kAdcPollTimeoutMs = 10u;
} // namespace

SoilAdc::SoilAdc(ADC_HandleTypeDef* hadc,
                 domain::ports::IPowerControl& power,
                 rtos::Mutex& adc_mutex)
    : hadc_(hadc), power_(power), adc_mutex_(adc_mutex) {}

uint16_t SoilAdc::readRawFiltered() {
    if (hadc_ == nullptr) {
        return 0u;
    }

    rtos::LockGuard lock(adc_mutex_);
    if (!lock.isLocked()) {
        return 0u;
    }

    /* power_.sensorsPowerUp() already handles probe rail settle (35 ms). */
    power_.sensorsPowerUp();

    ADC_ChannelConfTypeDef cfg{};
    cfg.Channel = ADC_CHANNEL_7;
    cfg.Rank = ADC_REGULAR_RANK_1;
    cfg.SamplingTime = ADC_SAMPLETIME_41CYCLES_5;
    (void)HAL_ADC_ConfigChannel(hadc_, &cfg);

    uint32_t sum = 0u;
    uint8_t valid = 0u;
    for (uint8_t i = 0u; i < kSoilSampleCount; ++i) {
        (void)HAL_ADC_Start(hadc_);
        if (HAL_ADC_PollForConversion(hadc_, kAdcPollTimeoutMs) == HAL_OK) {
            sum += HAL_ADC_GetValue(hadc_);
            ++valid;
        }
    }

    power_.sensorsPowerDown();
    return (valid > 0u) ? static_cast<uint16_t>(sum / valid) : 0u;
}

void SoilAdc::setWatchdogThreshold(uint16_t htr) {
    rtos::LockGuard lock(adc_mutex_);
    if ((hadc_ != nullptr) && (hadc_->Instance != nullptr)) {
        hadc_->Instance->HTR = htr;
        hadc_->Instance->LTR = 0u;
    }
}

uint16_t SoilAdc::watchdogThreshold() const {
    rtos::LockGuard lock(adc_mutex_);
    if ((hadc_ != nullptr) && (hadc_->Instance != nullptr)) {
        return static_cast<uint16_t>(hadc_->Instance->HTR);
    }
    return 4095u;
}

} // namespace bsp
