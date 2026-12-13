/**
 * @file ble_uart.hpp
 * @brief STM32 UART DMA transport and GPIO power/wakeup control for nRF52805 BLE module.
 */

#ifndef PLANTER_BSP_BLE_UART_HPP_
#define PLANTER_BSP_BLE_UART_HPP_

#include <cstddef>
#include <cstdint>
#include "main.h"
#include "mutex.hpp"
#include "ports/i_ble_transport.hpp"

namespace bsp {

/**
 * @brief Manages UART DMA transmission, RF control pins, and RTC backup counter registers.
 */
class BleUart final : public domain::ports::IBleTransport {
public:
    using domain::ports::IBleTransport::kMaxFrameSize;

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
     * @brief Enable UART lines, wake nRF52805, transmit frame via DMA, wait, and isolate UART.
     * @param frame Pointer to complete UART frame bytes.
     * @param len   Frame length in bytes (1..kMaxFrameSize).
     * @return true if DMA transmission started and completed cleanly.
     */
    bool transmitFrame(const uint8_t* frame, size_t len) override;

private:
    void setUartEnabled(bool enable);
    void wakeupModule();
    bool waitForTxComplete(uint32_t timeout_ms);

    UART_HandleTypeDef* huart_;
    RTC_HandleTypeDef* hrtc_;
    rtos::Mutex& tx_mutex_;
    uint8_t dma_buf_[kMaxFrameSize]{};
};

} // namespace bsp

#endif /* PLANTER_BSP_BLE_UART_HPP_ */
