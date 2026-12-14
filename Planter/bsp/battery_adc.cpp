/**
 * @file battery_adc.cpp
 * @brief Implementation of @ref bsp::BatteryAdc.
 */

#include "battery_adc.hpp"
#include <array>

namespace bsp {

namespace {
struct LipoLutEntry {
    uint16_t voltage_mv;
    uint8_t soc_pct;
};

constexpr std::array<LipoLutEntry, 9> kLipoSocTable = {{
    {4180u, 100u},
    {4100u,  90u},
    {4000u,  80u},
    {3900u,  65u},
    {3800u,  45u},
    {3700u,  20u},
    {3600u,  10u},
    {3500u,   5u},
    {3300u,   0u}
}};

constexpr uint8_t kBatterySamples = 32u;
constexpr uint32_t kAdcPollTimeoutMs = 10u;
} // namespace

BatteryAdc::BatteryAdc(ADC_HandleTypeDef* hadc, rtos::Mutex& adc_mutex)
    : hadc_(hadc), adc_mutex_(adc_mutex) {}

uint16_t BatteryAdc::sampleChannelAverage(uint32_t channel, uint8_t samples) {
    if (hadc_ == nullptr) {
        return 0u;
    }

    ADC_ChannelConfTypeDef cfg{};
    cfg.Channel = channel;
    cfg.Rank = ADC_REGULAR_RANK_1;
    cfg.SamplingTime = ADC_SAMPLETIME_239CYCLES_5;
    (void)HAL_ADC_ConfigChannel(hadc_, &cfg);

    /* Discard first conversion after channel switch. */
    (void)HAL_ADC_Start(hadc_);
    (void)HAL_ADC_PollForConversion(hadc_, kAdcPollTimeoutMs);
    (void)HAL_ADC_GetValue(hadc_);

    uint32_t sum = 0u;
    uint8_t valid = 0u;
    for (uint8_t i = 0u; i < samples; ++i) {
        (void)HAL_ADC_Start(hadc_);
        if (HAL_ADC_PollForConversion(hadc_, kAdcPollTimeoutMs) == HAL_OK) {
            sum += HAL_ADC_GetValue(hadc_);
            ++valid;
        }
    }
    return (valid > 0u) ? static_cast<uint16_t>(sum / valid) : 0u;
}

uint16_t BatteryAdc::readVoltageCentiV() {
    if (hadc_ == nullptr) {
        return 0u;
    }

    rtos::LockGuard lock(adc_mutex_);
    if (!lock.isLocked()) {
        return 0u;
    }

    const uint16_t vref_raw = sampleChannelAverage(ADC_CHANNEL_VREFINT, kBatterySamples);
    const uint16_t bat_raw = sampleChannelAverage(ADC_CHANNEL_2, kBatterySamples);

    /* Restore ADC to soil moisture channel, then power down ADC analog block & VREFINT
     * so STOP mode never inherits ADON=1 / TSVREFE=1 (~650-800 uA leak on STM32F103). */
    ADC_ChannelConfTypeDef cfg{};
    cfg.Channel = ADC_CHANNEL_7;
    cfg.Rank = ADC_REGULAR_RANK_1;
    cfg.SamplingTime = ADC_SAMPLETIME_41CYCLES_5;
    (void)HAL_ADC_ConfigChannel(hadc_, &cfg);

    (void)HAL_ADC_Stop(hadc_);
    if (hadc_->Instance != nullptr) {
        hadc_->Instance->CR2 &= ~ADC_CR2_TSVREFE;
    }

    if (vref_raw == 0u) {
        return 0u;
    }

    /* 1M+1M divider (ratio 2.0), VREFINT = 1200 mV -> centiV = (240 * bat_raw) / vref_raw */
    const uint32_t v_bat = (static_cast<uint32_t>(bat_raw) * 240u + (vref_raw / 2u)) / vref_raw;
    return static_cast<uint16_t>(v_bat);
}

uint8_t BatteryAdc::convertVoltageToPercent(uint16_t voltage_centi_v) {
    const uint16_t mv = static_cast<uint16_t>(voltage_centi_v * 10u);

    if (mv >= kLipoSocTable.front().voltage_mv) {
        return 100u;
    }
    if (mv <= kLipoSocTable.back().voltage_mv) {
        return 0u;
    }

    for (size_t i = 0u; i < (kLipoSocTable.size() - 1u); ++i) {
        if (mv >= kLipoSocTable[i + 1u].voltage_mv) {
            const uint32_t v_high = kLipoSocTable[i].voltage_mv;
            const uint32_t v_low = kLipoSocTable[i + 1u].voltage_mv;
            const uint32_t soc_high = kLipoSocTable[i].soc_pct;
            const uint32_t soc_low = kLipoSocTable[i + 1u].soc_pct;
            return static_cast<uint8_t>(soc_low + ((mv - v_low) * (soc_high - soc_low)) / (v_high - v_low));
        }
    }
    return 0u;
}

} // namespace bsp
