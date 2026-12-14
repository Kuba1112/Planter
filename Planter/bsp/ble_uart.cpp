/**
 * @file ble_uart.cpp
 * @brief Implementation of @ref bsp::BleUart with low-power READY + early ACK handshake
 *        and automatic RF_RST recovery.
 */

#include "ble_uart.hpp"
#include <cstring>
#include "cmsis_os.h"

namespace bsp {

namespace {
constexpr uint32_t kWakeupPulseMs        = 5u;
constexpr uint32_t kReadyTimeoutMs       = 200u;
constexpr uint32_t kTxCompleteTimeoutMs  = 15u;
constexpr uint32_t kAckTimeoutMs         = 30u;
constexpr uint32_t kRxPayloadTimeoutMs   = 15u;
constexpr uint32_t kMaxGlitchBytes       = 16u;
constexpr uint32_t kUartRxDoneFlag       = (1u << 28u);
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
    ++reset_count_;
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

void BleUart::pulseWakeup() {
    HAL_GPIO_WritePin(RF_WAKEUP_GPIO_Port, RF_WAKEUP_Pin, GPIO_PIN_SET);
    osDelay(kWakeupPulseMs);
    HAL_GPIO_WritePin(RF_WAKEUP_GPIO_Port, RF_WAKEUP_Pin, GPIO_PIN_RESET);
}

void BleUart::onRxCompleteFromIsr() {
    if (!rx_active_) {
        return;
    }
    const uint8_t next_head = static_cast<uint8_t>((rx_head_ + 1u) & kRxRingMask);
    if (next_head != rx_tail_) {
        rx_ring_[rx_head_] = rx_isr_byte_;
        rx_head_ = next_head;
    }
    if (huart_ != nullptr) {
        (void)HAL_UART_Receive_IT(huart_, &rx_isr_byte_, 1u);
    }
    osThreadId_t waiter = const_cast<osThreadId_t>(rx_waiter_);
    if (waiter != nullptr) {
        (void)osThreadFlagsSet(waiter, kUartRxDoneFlag);
    }
}

void BleUart::onRxErrorFromIsr() {
    if (!rx_active_ || (huart_ == nullptr)) {
        return;
    }
    __HAL_UART_CLEAR_OREFLAG(huart_);
    (void)HAL_UART_Receive_IT(huart_, &rx_isr_byte_, 1u);
}

bool BleUart::startRxCapture() {
    if (huart_ == nullptr) {
        return false;
    }
    rx_head_ = 0u;
    rx_tail_ = 0u;
    rx_waiter_ = osThreadGetId();
    rx_active_ = true;
    __HAL_UART_CLEAR_OREFLAG(huart_);
    if (HAL_UART_Receive_IT(huart_, &rx_isr_byte_, 1u) != HAL_OK) {
        rx_active_ = false;
        rx_waiter_ = nullptr;
        return false;
    }
    return true;
}

void BleUart::stopRxCapture() {
    rx_active_ = false;
    rx_waiter_ = nullptr;
    if (huart_ != nullptr) {
        (void)HAL_UART_AbortReceive(huart_);
    }
}

bool BleUart::popRxByte(uint8_t& out, uint32_t timeout_ms) {
    const uint32_t start = HAL_GetTick();
    for (;;) {
        if (rx_tail_ != rx_head_) {
            out = rx_ring_[rx_tail_];
            rx_tail_ = static_cast<uint8_t>((rx_tail_ + 1u) & kRxRingMask);
            return true;
        }
        const uint32_t elapsed = HAL_GetTick() - start;
        if (elapsed >= timeout_ms) {
            return false;
        }
        osThreadId_t self = osThreadGetId();
        if (self == nullptr) {
            const uint32_t flags =
                osThreadFlagsWait(kUartRxDoneFlag, osFlagsWaitAny, timeout_ms - elapsed);
            if (((flags & 0x80000000u) != 0u) || (rx_tail_ == rx_head_)) {
                return false;
            }
            continue;
        }
        (void)osThreadFlagsClear(kUartRxDoneFlag);
        if (rx_tail_ != rx_head_) {
            continue;
        }
        const uint32_t flags =
            osThreadFlagsWait(kUartRxDoneFlag, osFlagsWaitAny, timeout_ms - elapsed);
        if (((flags & 0x80000000u) != 0u) && (rx_tail_ == rx_head_)) {
            return false;
        }
    }
}

bool BleUart::receiveBytes(uint8_t* dst, uint16_t len, uint32_t timeout_ms) {
    if ((dst == nullptr) || (len == 0u) || (timeout_ms == 0u)) {
        return false;
    }
    const uint32_t start = HAL_GetTick();
    for (uint16_t i = 0u; i < len; ++i) {
        const uint32_t elapsed = HAL_GetTick() - start;
        if (elapsed >= timeout_ms) {
            return false;
        }
        if (!popRxByte(dst[i], timeout_ms - elapsed)) {
            return false;
        }
    }
    return true;
}

bool BleUart::waitForReady(uint32_t timeout_ms) {
    const uint32_t start = HAL_GetTick();
    for (uint32_t i = 0u; i < kMaxGlitchBytes; ++i) {
        const uint32_t elapsed = HAL_GetTick() - start;
        if (elapsed >= timeout_ms) {
            return false;
        }
        uint8_t byte = 0u;
        const uint32_t remaining = timeout_ms - elapsed;
        if (!receiveBytes(&byte, 1u, remaining)) {
            return false;
        }
        if (byte == BLE_BRIDGE_READY_BYTE) {
            return true;
        }
    }
    return false;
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

bool BleUart::receiveResponse(ble_bridge_frame_t& out_rsp, uint32_t timeout_ms) {
    uint8_t rx_buf[BLE_BRIDGE_MAX_FRAME_LEN]{};

    /* 1. Synchronize on frame START byte (0xAA), skipping any leading glitch byte. */
    const uint32_t start = HAL_GetTick();
    bool got_start = false;
    for (uint32_t i = 0u; i < kMaxGlitchBytes; ++i) {
        const uint32_t elapsed = HAL_GetTick() - start;
        if (elapsed >= timeout_ms) {
            return false;
        }
        uint8_t b = 0u;
        if (!receiveBytes(&b, 1u, timeout_ms - elapsed)) {
            return false;
        }
        if (b == BLE_BRIDGE_START_BYTE) {
            rx_buf[0] = b;
            got_start = true;
            break;
        }
    }
    if (!got_start) {
        return false;
    }

    /* 2. Read [CMD, LEN] */
    if (!receiveBytes(&rx_buf[1], 2u, kRxPayloadTimeoutMs)) {
        return false;
    }
    const uint8_t payload_len = rx_buf[2];
    if (payload_len > BLE_BRIDGE_MAX_PAYLOAD) {
        return false;
    }

    /* 3. Read [PAYLOAD (payload_len), CRC8, STOP] */
    const uint16_t tail_len = static_cast<uint16_t>(payload_len + BLE_BRIDGE_TRAILER_LEN);
    if (!receiveBytes(&rx_buf[3], tail_len, kRxPayloadTimeoutMs)) {
        return false;
    }

    const size_t total_len = BLE_BRIDGE_OVERHEAD_LEN + static_cast<size_t>(payload_len);
    return ble_bridge_decode(rx_buf, total_len, &out_rsp) == BLE_DECODE_OK;
}

BleUart::TransactResult BleUart::transactOnce(const uint8_t* tx_frame,
                                              size_t tx_len,
                                              uint8_t expected_rsp_cmd,
                                              ble_bridge_frame_t& out_rsp) {
    (void)waitForTxComplete(kTxCompleteTimeoutMs);
    std::memcpy(dma_buf_, tx_frame, tx_len);

    setUartEnabled(true);

    TransactResult result = TransactResult::Failed;
    if (startRxCapture()) {
        pulseWakeup();

        if (waitForReady(kReadyTimeoutMs)) {
            const HAL_StatusTypeDef rc =
                HAL_UART_Transmit_DMA(huart_, dma_buf_, static_cast<uint16_t>(tx_len));
            if ((rc == HAL_OK) && waitForTxComplete(kTxCompleteTimeoutMs)) {
                if (receiveResponse(out_rsp, kAckTimeoutMs)) {
                    if (out_rsp.cmd == expected_rsp_cmd) {
                        if ((expected_rsp_cmd != BLE_RSP_ACK) ||
                            ((out_rsp.len == BLE_RSP_ACK_PAYLOAD_LEN) &&
                             (out_rsp.payload[1] == BLE_STATUS_OK))) {
                            result = TransactResult::Ok;
                        }
                    } else if ((out_rsp.cmd == BLE_RSP_NACK) &&
                               (out_rsp.len == BLE_RSP_ACK_PAYLOAD_LEN) &&
                               (out_rsp.payload[1] == BLE_ERR_CRC)) {
                        result = TransactResult::NackCrc;
                    }
                }
            }
        }
        stopRxCapture();
    }

    /* Immediately isolate UART lines so STM32 can return to STOP (~20-25 ms total awake). */
    setUartEnabled(false);
    return result;
}

bool BleUart::transactWithRecovery(const uint8_t* tx_frame,
                                   size_t tx_len,
                                   uint8_t expected_rsp_cmd,
                                   ble_bridge_frame_t& out_rsp) {
    const TransactResult first = transactOnce(tx_frame, tx_len, expected_rsp_cmd, out_rsp);
    if (first == TransactResult::Ok) {
        consecutive_failures_ = 0u;
        return true;
    }

    ++tx_error_count_;
    ++consecutive_failures_;

    /* Transient UART CRC error: retry once immediately without resetting nRF. */
    if (first == TransactResult::NackCrc) {
        if (transactOnce(tx_frame, tx_len, expected_rsp_cmd, out_rsp) == TransactResult::Ok) {
            consecutive_failures_ = 0u;
            return true;
        }
        ++tx_error_count_;
        ++consecutive_failures_;
    }

    /* After 2 consecutive failures, hard-reset nRF52805 and retry once. */
    if (consecutive_failures_ >= kResetFailureThreshold) {
        hardReset();
        consecutive_failures_ = 0u;
        if (transactOnce(tx_frame, tx_len, expected_rsp_cmd, out_rsp) == TransactResult::Ok) {
            return true;
        }
        ++tx_error_count_;
        ++consecutive_failures_;
    }

    return false;
}

bool BleUart::transmitFrame(const uint8_t* frame, size_t len) {
    if ((huart_ == nullptr) || (frame == nullptr) ||
        (len < BLE_BRIDGE_OVERHEAD_LEN) || (len > kMaxFrameSize)) {
        return false;
    }

    rtos::LockGuard lock(tx_mutex_);
    if (!lock.isLocked()) {
        return false;
    }

    ble_bridge_frame_t rsp{};
    return transactWithRecovery(frame, len, BLE_RSP_ACK, rsp);
}

bool BleUart::queryModuleInfo(domain::ports::BleModuleInfo& out) {
    if (huart_ == nullptr) {
        return false;
    }

    rtos::LockGuard lock(tx_mutex_);
    if (!lock.isLocked()) {
        return false;
    }

    uint8_t req[BLE_BRIDGE_OVERHEAD_LEN]{};
    const size_t req_len = ble_bridge_encode(BLE_CMD_GET_INFO, nullptr, 0u, req, sizeof(req));
    if (req_len == 0u) {
        return false;
    }

    ble_bridge_frame_t rsp{};
    if (!transactWithRecovery(req, req_len, BLE_RSP_INFO, rsp)) {
        return false;
    }

    ble_bridge_info_t parsed{};
    if (ble_bridge_parse_info(rsp.payload, rsp.len, &parsed) == 0) {
        return false;
    }

    out.fw_major = parsed.fw_major;
    out.fw_minor = parsed.fw_minor;
    out.fw_patch = parsed.fw_patch;
    std::memcpy(out.mac.data(), parsed.mac, out.mac.size());
    return true;
}

} // namespace bsp
