/**
 * @file ble_uart.cpp
 * @brief Implementation of @ref bsp::BleUart.
 */

#include "ble_uart.hpp"
#include <cstring>
#include "cmsis_os.h"

namespace bsp {

namespace {
constexpr uint32_t kWakeupPulseMs = 5u;
constexpr uint32_t kNrfBootWaitMs = 200u;
constexpr uint32_t kTxCompleteTimeoutMs = 10u;
constexpr uint32_t kPostTxSettleMs = 3u;
} // namespace

BleUart::BleUart(UART_HandleTypeDef* huart,
                 RTC_HandleTypeDef* hrtc,
                 rtos::Mutex& tx_mutex)
    : huart_(huart), hrtc_(hrtc), tx_mutex_(tx_mutex) {}

void BleUart::init() {
    HAL_GPIO_WritePin(RF_RST_GPIO_Port, RF_RST_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(RF_WAKEUP_GPIO_Port, RF_WAKEUP_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(RF_UART_PD_GPIO_Port, RF_UART_PD_Pin, GPIO_PIN_RESET);
    HAL_PWR_EnableBkUpAccess();
}

void BleUart::hardReset() {
    HAL_GPIO_WritePin(RF_RST_GPIO_Port, RF_RST_Pin, GPIO_PIN_RESET);
    osDelay(10u);
    HAL_GPIO_WritePin(RF_RST_GPIO_Port, RF_RST_Pin, GPIO_PIN_SET);
    osDelay(10u);
}

uint32_t BleUart::readBackupCounter() const {
    if (hrtc_ == nullptr) {
        return 0u;
    }
    HAL_PWR_EnableBkUpAccess();
    const uint32_t high = HAL_RTCEx_BKUPRead(hrtc_, RTC_BKP_DR1);
    const uint32_t low = HAL_RTCEx_BKUPRead(hrtc_, RTC_BKP_DR2);
    return (high << 16u) | (low & 0xFFFFu);
}

void BleUart::writeBackupCounter(uint32_t value) const {
    if (hrtc_ == nullptr) {
        return;
    }
    HAL_PWR_EnableBkUpAccess();
    HAL_RTCEx_BKUPWrite(hrtc_, RTC_BKP_DR1, (value >> 16u) & 0xFFFFu);
    HAL_RTCEx_BKUPWrite(hrtc_, RTC_BKP_DR2, value & 0xFFFFu);
}

void BleUart::setUartEnabled(bool enable) {
    HAL_GPIO_WritePin(RF_UART_PD_GPIO_Port, RF_UART_PD_Pin, enable ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void BleUart::wakeupModule() {
    HAL_GPIO_WritePin(RF_WAKEUP_GPIO_Port, RF_WAKEUP_Pin, GPIO_PIN_SET);
    osDelay(kWakeupPulseMs);
    HAL_GPIO_WritePin(RF_WAKEUP_GPIO_Port, RF_WAKEUP_Pin, GPIO_PIN_RESET);
    osDelay(kNrfBootWaitMs);
}

bool BleUart::waitForTxComplete(uint32_t timeout_ms) {
    if (huart_ == nullptr) {
        return false;
    }
    const uint32_t start = HAL_GetTick();
    while ((huart_->gState != HAL_UART_STATE_READY) ||
           (__HAL_UART_GET_FLAG(huart_, UART_FLAG_TC) == RESET)) {
        if ((HAL_GetTick() - start) >= timeout_ms) {
            return false;
        }
        osDelay(1u);
    }
    return true;
}

bool BleUart::transmitFrame(const uint8_t* frame, size_t len) {
    if ((huart_ == nullptr) || (frame == nullptr) || (len == 0u) || (len > kMaxFrameSize)) {
        return false;
    }

    rtos::LockGuard lock(tx_mutex_);
    if (!lock.isLocked()) {
        return false;
    }

    (void)waitForTxComplete(kTxCompleteTimeoutMs);
    std::memcpy(dma_buf_, frame, len);

    setUartEnabled(true);
    wakeupModule();

    const HAL_StatusTypeDef rc = HAL_UART_Transmit_DMA(huart_, dma_buf_, static_cast<uint16_t>(len));
    const bool completed = (rc == HAL_OK) && waitForTxComplete(kTxCompleteTimeoutMs);
    osDelay(kPostTxSettleMs);
    setUartEnabled(false);

    return completed;
}

} // namespace bsp
