/**
 * @file ble_uart.hpp
 * @brief STM32 UART DMA transport, low-power READY + early ACK handshake, and auto-recovery
 *        for the nRF52805 BLE bridge module.
 */

#ifndef PLANTER_BSP_BLE_UART_HPP_
#define PLANTER_BSP_BLE_UART_HPP_

#include <cstddef>
#include <cstdint>
#include "ble_bridge_protocol.h"
#include "main.h"
#include "mutex.hpp"
#include "ports/i_ble_transport.hpp"

namespace bsp {

/**
 * @brief Manages UART DMA TX/RX handshake, RF control pins, recovery resets, and RTC backup counter.
 */
class BleUart final : public domain::ports::IBleTransport {
public:
    using domain::ports::IBleTransport::kMaxFrameSize;
    static constexpr uint8_t kResetFailureThreshold = 2u;

    BleUart(UART_HandleTypeDef* huart,
            RTC_HandleTypeDef* hrtc,
            rtos::Mutex& tx_mutex);

    /** @brief Set safe default GPIO states (RF_RST=HIGH, RF_WAKEUP=LOW, RF_UART_PD=LOW). */
    void init() override;

    /** @brief Perform an active-low reset pulse on RF_RST. */
    void hardReset();

    /** @return 32-bit counter stored across RTC backup registers BKP_DR1/DR2. */
    uint32_t readBackupCounter() const override;

    /** @brief Persist a 32-bit counter to RTC backup registers BKP_DR1/DR2. */
    void writeBackupCounter(uint32_t value) const override;

    /**
     * @brief Wake nRF52805, wait for READY (0xA5), transmit command frame, verify early ACK,
     *        and immediately isolate UART. Automatically triggers hardReset() after 2 failures.
     * @param frame Pointer to complete encoded bridge frame bytes.
     * @param len   Frame length in bytes (BLE_BRIDGE_OVERHEAD_LEN..kMaxFrameSize).
     * @return true if nRF52805 acknowledged the frame with BLE_STATUS_OK.
     */
    bool transmitFrame(const uint8_t* frame, size_t len) override;

    /**
     * @brief Query nRF52805 FW version and factory FICR static random MAC via BLE_CMD_GET_INFO.
     * @param out Populated with version and 6-byte MSB-first MAC on success.
     * @return true if valid BLE_RSP_INFO was received.
     */
    bool queryModuleInfo(domain::ports::BleModuleInfo& out) override;

    /** @return Total failed UART/ACK transactions since boot. */
    uint32_t txErrorCount() const { return tx_error_count_; }

    /** @return Number of automatic RF_RST hard resets triggered since boot. */
    uint32_t resetCount() const { return reset_count_; }

    /** @brief ISR hook called from HAL_UART_RxCpltCallback() when RX finishes. */
    void onRxCompleteFromIsr();

    /** @brief ISR hook called from HAL_UART_ErrorCallback() on framing/overrun error. */
    void onRxErrorFromIsr();

private:
    enum class TransactResult : uint8_t {
        Ok = 0,
        NackCrc,
        Failed
    };

    void setUartEnabled(bool enable);
    void pulseWakeup();
    bool startRxCapture();
    void stopRxCapture();
    bool popRxByte(uint8_t& out, uint32_t timeout_ms);
    bool receiveBytes(uint8_t* dst, uint16_t len, uint32_t timeout_ms);
    bool waitForReady(uint32_t timeout_ms);
    bool waitForTxComplete(uint32_t timeout_ms);
    bool receiveResponse(ble_bridge_frame_t& out_rsp, uint32_t timeout_ms);
    TransactResult transactOnce(const uint8_t* tx_frame,
                                size_t tx_len,
                                uint8_t expected_rsp_cmd,
                                ble_bridge_frame_t& out_rsp);
    bool transactWithRecovery(const uint8_t* tx_frame,
                              size_t tx_len,
                              uint8_t expected_rsp_cmd,
                              ble_bridge_frame_t& out_rsp);

    static constexpr size_t kRxRingSize = 64u;
    static constexpr uint8_t kRxRingMask = static_cast<uint8_t>(kRxRingSize - 1u);

    UART_HandleTypeDef* huart_;
    RTC_HandleTypeDef* hrtc_;
    rtos::Mutex& tx_mutex_;
    uint8_t dma_buf_[kMaxFrameSize]{};
    uint8_t rx_ring_[kRxRingSize]{};
    uint8_t rx_isr_byte_{0u};
    volatile uint8_t rx_head_{0u};
    volatile uint8_t rx_tail_{0u};
    volatile bool rx_active_{false};
    volatile void* rx_waiter_{nullptr};
    uint8_t consecutive_failures_{0u};
    uint32_t tx_error_count_{0u};
    uint32_t reset_count_{0u};
};

} // namespace bsp

#endif /* PLANTER_BSP_BLE_UART_HPP_ */
