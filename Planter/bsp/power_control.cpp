/**
 * @file power_control.cpp
 * @brief Implementation of @ref bsp::PowerControl.
 */

#include "power_control.hpp"
#include "cmsis_os.h"
#include "mutex.hpp"

namespace bsp {

namespace {
constexpr uint32_t kRtcSyncMaxIter       = 0x1FFFFu;
constexpr uint32_t kRtcDoubleReadMaxIter = 16u;
constexpr uint32_t kEdgeSyncTimeoutMs    = 250u;
constexpr uint32_t kMeasureTimeoutMs     = 450u;
} // namespace

PowerControl::PowerControl(RTC_HandleTypeDef* hrtc,
                           ADC_HandleTypeDef* hadc,
                           GPIO_TypeDef* sensor_pwr_port,
                           uint16_t sensor_pwr_pin)
    : hrtc_(hrtc),
      hadc_(hadc),
      sensor_pwr_port_(sensor_pwr_port),
      sensor_pwr_pin_(sensor_pwr_pin) {}

void PowerControl::configureUnusedPins() {
    HAL_DBGMCU_DisableDBGStopMode();

    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();

    GPIO_InitTypeDef gpio{};
    gpio.Mode = GPIO_MODE_ANALOG;

    gpio.Pin = GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15;
    HAL_GPIO_Init(GPIOC, &gpio);

    gpio.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2;
    HAL_GPIO_Init(GPIOD, &gpio);
}

uint32_t PowerControl::computeCalibratedLsiHz(uint32_t elapsed_ms) {
    if (elapsed_ms == 0u) {
        return kNominalLsiHz;
    }
    const uint32_t hz = (kCalibLsiCycles * 1000u + (elapsed_ms / 2u)) / elapsed_ms;
    if ((hz < kMinValidLsiHz) || (hz > kMaxValidLsiHz)) {
        return kNominalLsiHz;
    }
    return hz;
}

void PowerControl::writeRtcPrescalerAndCounter(uint32_t prl, bool restore_counter, uint32_t counter_val) {
    if ((hrtc_ == nullptr) || (hrtc_->Instance == nullptr)) {
        return;
    }
    HAL_PWR_EnableBkUpAccess();
    for (uint32_t i = 0u; i < kRtcSyncMaxIter; ++i) {
        if ((hrtc_->Instance->CRL & RTC_CRL_RTOFF) != 0u) {
            break;
        }
    }
    hrtc_->Instance->CRL |= RTC_CRL_CNF;
    hrtc_->Instance->PRLH = (prl >> 16u) & 0x0Fu;
    hrtc_->Instance->PRLL = prl & 0xFFFFu;
    if (restore_counter) {
        hrtc_->Instance->CNTH = (counter_val >> 16u) & 0xFFFFu;
        hrtc_->Instance->CNTL = counter_val & 0xFFFFu;
    }
    hrtc_->Instance->CRL &= ~RTC_CRL_CNF;
    for (uint32_t i = 0u; i < kRtcSyncMaxIter; ++i) {
        if ((hrtc_->Instance->CRL & RTC_CRL_RTOFF) != 0u) {
            break;
        }
    }
}

uint32_t PowerControl::calibrateLsiRtc() {
    if ((hrtc_ == nullptr) || (hrtc_->Instance == nullptr)) {
        calibrated_lsi_hz_ = kNominalLsiHz;
        return calibrated_lsi_hz_;
    }

    const uint32_t saved_counter = rtcCounter();

    /* Temporarily divide LSI by 4000 (~100 ms/tick) and measure 2 full ticks against HSI 1 kHz tick. */
    writeRtcPrescalerAndCounter(kCalibPrl, false, 0u);

    const uint32_t init_cnt = rtcCounter();
    const uint32_t sync_start = HAL_GetTick();
    uint32_t edge_cnt = init_cnt;
    bool synced = false;
    while ((HAL_GetTick() - sync_start) < kEdgeSyncTimeoutMs) {
        edge_cnt = rtcCounter();
        if (edge_cnt != init_cnt) {
            synced = true;
            break;
        }
    }

    uint32_t measured_hz = kNominalLsiHz;
    if (synced) {
        const uint32_t t0 = HAL_GetTick();
        const uint32_t target_cnt = edge_cnt + kCalibTicks;
        while ((HAL_GetTick() - t0) < kMeasureTimeoutMs) {
            if (rtcCounter() >= target_cnt) {
                const uint32_t elapsed_ms = HAL_GetTick() - t0;
                measured_hz = computeCalibratedLsiHz(elapsed_ms);
                break;
            }
        }
    }

    /* Program calibrated 1 Hz hardware prescaler (f_LSI - 1) and restore RTC seconds counter. */
    writeRtcPrescalerAndCounter(measured_hz - 1u, true, saved_counter);
    calibrated_lsi_hz_ = measured_hz;
    return calibrated_lsi_hz_;
}

uint8_t PowerControl::sensorPowerRefCount() const {
    rtos::CriticalSection cs;
    return sensor_power_refcount_;
}

void PowerControl::sensorsPowerUp() {
    bool should_power_on = false;
    {
        rtos::CriticalSection cs;
        if (sensor_power_refcount_ == 0u) {
            should_power_on = true;
        }
        if (sensor_power_refcount_ < 0xFFu) {
            sensor_power_refcount_ = static_cast<uint8_t>(sensor_power_refcount_ + 1u);
        }
    }

    if (!should_power_on) {
        return;
    }

    if (sensor_pwr_port_ != nullptr) {
        HAL_GPIO_WritePin(sensor_pwr_port_, sensor_pwr_pin_, GPIO_PIN_SET);
    }
    osDelay(kSensorPowerSettleMs);

    if (hadc_ != nullptr) {
        if (!adc_calibrated_) {
            (void)HAL_ADCEx_Calibration_Start(hadc_);
            adc_calibrated_ = true;
        }
        __HAL_ADC_CLEAR_FLAG(hadc_, ADC_FLAG_EOC | ADC_FLAG_AWD | ADC_FLAG_STRT);
    }
}

void PowerControl::sensorsPowerDown() {
    bool should_power_off = false;
    {
        rtos::CriticalSection cs;
        if (sensor_power_refcount_ > 0u) {
            sensor_power_refcount_ = static_cast<uint8_t>(sensor_power_refcount_ - 1u);
            if (sensor_power_refcount_ == 0u) {
                should_power_off = true;
            }
        } else {
            /* Already 0: still ensure hardware pin is safely OFF on explicit calls */
            should_power_off = true;
        }
    }

    if (!should_power_off) {
        return;
    }

    if (hadc_ != nullptr) {
        (void)HAL_ADC_Stop(hadc_);
        __HAL_ADC_CLEAR_FLAG(hadc_, ADC_FLAG_EOC | ADC_FLAG_AWD | ADC_FLAG_STRT);
    }
    if (sensor_pwr_port_ != nullptr) {
        HAL_GPIO_WritePin(sensor_pwr_port_, sensor_pwr_pin_, GPIO_PIN_RESET);
    }
}

uint32_t PowerControl::rtcCounter() const {
    if ((hrtc_ == nullptr) || (hrtc_->Instance == nullptr)) {
        return 0u;
    }

    hrtc_->Instance->CRL &= ~RTC_CRL_RSF;
    for (uint32_t i = 0u; i < kRtcSyncMaxIter; ++i) {
        if ((hrtc_->Instance->CRL & RTC_CRL_RSF) != 0u) {
            break;
        }
    }

    uint32_t high1 = 0u;
    uint32_t low = 0u;
    for (uint32_t i = 0u; i < kRtcDoubleReadMaxIter; ++i) {
        high1 = hrtc_->Instance->CNTH;
        low = hrtc_->Instance->CNTL;
        const uint32_t high2 = hrtc_->Instance->CNTH;
        if (high1 == high2) {
            break;
        }
    }
    return (high1 << 16u) | low;
}

void PowerControl::clearRtcAlarmFlagSync() {
    if ((hrtc_ == nullptr) || (hrtc_->Instance == nullptr)) {
        return;
    }
    for (uint32_t i = 0u; i < kRtcSyncMaxIter; ++i) {
        if ((hrtc_->Instance->CRL & RTC_CRL_RTOFF) != 0u) {
            break;
        }
    }
    hrtc_->Instance->CRL &= ~RTC_CRL_ALRF;
    for (uint32_t i = 0u; i < kRtcSyncMaxIter; ++i) {
        if ((hrtc_->Instance->CRL & RTC_CRL_RTOFF) != 0u) {
            break;
        }
    }
}

void PowerControl::setRtcAlarmSeconds(uint32_t seconds_to_sleep) {
    if ((hrtc_ == nullptr) || (hrtc_->Instance == nullptr)) {
        return;
    }

    __HAL_RTC_ALARM_DISABLE_IT(hrtc_, RTC_IT_ALRA);
    clearRtcAlarmFlagSync();

    const uint32_t current = rtcCounter();
    const uint32_t alarm_time = current + seconds_to_sleep;

    for (uint32_t i = 0u; i < kRtcSyncMaxIter; ++i) {
        if ((hrtc_->Instance->CRL & RTC_CRL_RTOFF) != 0u) {
            break;
        }
    }
    hrtc_->Instance->CRL |= RTC_CRL_CNF;
    hrtc_->Instance->ALRH = (alarm_time >> 16u);
    hrtc_->Instance->ALRL = (alarm_time & 0xFFFFu);
    hrtc_->Instance->CRL &= ~RTC_CRL_CNF;

    for (uint32_t i = 0u; i < kRtcSyncMaxIter; ++i) {
        if ((hrtc_->Instance->CRL & RTC_CRL_RTOFF) != 0u) {
            break;
        }
    }

    __HAL_RTC_ALARM_CLEAR_FLAG(hrtc_, RTC_FLAG_ALRAF);
    __HAL_RTC_EXTI_CLEAR_FLAG(RTC_EXTI_LINE_ALARM_EVENT);
    HAL_NVIC_ClearPendingIRQ(RTC_Alarm_IRQn);

    __HAL_RTC_ALARM_EXTI_ENABLE_IT();
    __HAL_RTC_ALARM_EXTI_ENABLE_RISING_EDGE();
    __HAL_RTC_ALARM_ENABLE_IT(hrtc_, RTC_IT_ALRA);
}

bool PowerControl::enterStopMode(uint32_t seconds_to_sleep,
                                 ShouldSleepFn should_sleep,
                                 void* ctx) {
    setRtcAlarmSeconds(seconds_to_sleep);

    /* Atomically verify sleep predicate before WFI so a concurrent button EXTI
     * wakeup can never be lost for the full 15 s sleep cycle. */
    bool entered = false;
    {
        rtos::CriticalSection cs;
        if ((should_sleep == nullptr) || should_sleep(ctx)) {
            HAL_SuspendTick();
            SysTick->CTRL &= ~SysTick_CTRL_TICKINT_Msk;

            __HAL_RTC_ALARM_EXTI_CLEAR_FLAG();
            HAL_NVIC_ClearPendingIRQ(RTC_Alarm_IRQn);

            /* Defensively ensure ADC analog block and VREFINT are powered down before STOP
             * (leaving ADON/TSVREFE set draws ~650-800 uA from VDDA throughout STOP mode). */
            if (hadc_ != nullptr) {
                (void)HAL_ADC_Stop(hadc_);
                if (hadc_->Instance != nullptr) {
                    hadc_->Instance->CR2 &= ~ADC_CR2_TSVREFE;
                }
            }

            /* Temporarily disable PVD comparator during STOP (~2.5 uA); pump is OFF and
             * Flash is never written while stopped. Re-enable immediately on wakeup. */
            const uint32_t saved_pvde = PWR->CR & PWR_CR_PVDE;
            if (saved_pvde != 0u) {
                PWR->CR &= ~PWR_CR_PVDE;
            }

            HAL_PWR_EnterSTOPMode(PWR_LOWPOWERREGULATOR_ON, PWR_STOPENTRY_WFI);

            if (saved_pvde != 0u) {
                PWR->CR |= PWR_CR_PVDE;
            }

            SysTick->CTRL |= SysTick_CTRL_TICKINT_Msk;
            HAL_ResumeTick();
            entered = true;
        }
    }

    if (entered) {
        clearRtcAlarmFlagSync();
    }
    return entered;
}

void PowerControl::handleRtcAlarmIrq() {
    /* Non-blocking ISR: never spin-wait on RTOFF inside an interrupt. */
    if ((RTC->CRL & RTC_CRL_RTOFF) != 0u) {
        RTC->CRL &= ~RTC_CRL_ALRF;
    }
    __HAL_RTC_ALARM_EXTI_CLEAR_FLAG();
}

} // namespace bsp
