#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <deque>
#include <vector>

#include "ble_bridge_protocol.h"
#include "ble_uart.hpp"
#include "fakes/fff_hal.hpp"
#include "mutex.hpp"

namespace {

std::deque<uint8_t> g_rx_stream;
std::vector<uint8_t> g_last_tx;
uint32_t g_tick_ms = 100u;
bsp::BleUart* g_active_ble = nullptr;
uint8_t* g_armed_rx_ptr = nullptr;
bool g_inject_timeout_once = false;

uint32_t fakeGetTick() {
    return g_tick_ms;
}

HAL_StatusTypeDef fakeUartTransmitDma(UART_HandleTypeDef*, const uint8_t* data, uint16_t size) {
    g_last_tx.assign(data, data + size);
    return HAL_OK;
}

HAL_StatusTypeDef fakeUartReceiveIt(UART_HandleTypeDef*, uint8_t* data, uint16_t) {
    g_armed_rx_ptr = data;
    return HAL_OK;
}

uint32_t fakeThreadFlagsWait(uint32_t flags, uint32_t, uint32_t timeout) {
    if (g_inject_timeout_once) {
        g_inject_timeout_once = false;
        g_tick_ms += timeout;
        return 0xFFFFFFFEu; /* osFlagsErrorTimeout */
    }
    if ((g_armed_rx_ptr == nullptr) || g_rx_stream.empty()) {
        g_tick_ms += timeout;
        return 0xFFFFFFFEu;
    }
    *g_armed_rx_ptr = g_rx_stream.front();
    g_rx_stream.pop_front();
    if (g_active_ble != nullptr) {
        g_active_ble->onRxCompleteFromIsr();
    }
    return flags;
}

void pushEncodedFrame(uint8_t cmd, const uint8_t* payload, uint8_t len) {
    uint8_t buf[BLE_BRIDGE_MAX_FRAME_LEN]{};
    const size_t n = ble_bridge_encode(cmd, payload, len, buf, sizeof(buf));
    ASSERT_GT(n, 0u);
    for (size_t i = 0u; i < n; ++i) {
        g_rx_stream.push_back(buf[i]);
    }
}

class BleUartTest : public ::testing::Test {
protected:
    void SetUp() override {
        test_fakes::resetHalFakes();
        g_rx_stream.clear();
        g_last_tx.clear();
        g_tick_ms = 100u;
        g_active_ble = nullptr;
        g_armed_rx_ptr = nullptr;
        g_inject_timeout_once = false;

        usart_regs_.SR = UART_FLAG_TC;
        huart_.Instance = &usart_regs_;
        huart_.gState = HAL_UART_STATE_READY;

        HAL_GetTick_fake.custom_fake = fakeGetTick;
        HAL_UART_Transmit_DMA_fake.custom_fake = fakeUartTransmitDma;
        HAL_UART_Receive_IT_fake.custom_fake = fakeUartReceiveIt;
        osThreadFlagsWait_fake.custom_fake = fakeThreadFlagsWait;

        ASSERT_TRUE(tx_mutex_.init());
    }

    USART_TypeDef usart_regs_{};
    UART_HandleTypeDef huart_{};
    RTC_HandleTypeDef hrtc_{};
    rtos::Mutex tx_mutex_{};
};

TEST_F(BleUartTest, TransmitFrameCompletesFastOnReadyAndEarlyAckWithoutBlind200msDelay) {
    bsp::BleUart ble(&huart_, &hrtc_, tx_mutex_);
    g_active_ble = &ble;

    const uint8_t bthome_payload[] = {0x41u, 0x01u, 0x02u, 0x03u};
    uint8_t tx_frame[BLE_BRIDGE_MAX_FRAME_LEN]{};
    const size_t tx_len =
        ble_bridge_encode(BLE_CMD_SEND_BTHOME, bthome_payload, sizeof(bthome_payload), tx_frame, sizeof(tx_frame));
    ASSERT_GT(tx_len, 0u);

    // Simulate one power-up glitch byte, then READY (0xA5), then early ACK(SEND_BTHOME, OK)
    g_rx_stream.push_back(0x00u);
    g_rx_stream.push_back(BLE_BRIDGE_READY_BYTE);
    const uint8_t ack_payload[2] = {BLE_CMD_SEND_BTHOME, BLE_STATUS_OK};
    pushEncodedFrame(BLE_RSP_ACK, ack_payload, sizeof(ack_payload));

    EXPECT_TRUE(ble.transmitFrame(tx_frame, tx_len));
    EXPECT_EQ(ble.txErrorCount(), 0u);
    EXPECT_EQ(ble.resetCount(), 0u);
    EXPECT_EQ(g_last_tx.size(), tx_len);

    // Ensure no legacy 200 ms blind delay was executed (only 5 ms wakeup pulse)
    for (unsigned i = 0u; i < osDelay_fake.call_count; ++i) {
        EXPECT_LE(osDelay_fake.arg0_history[i], 10u);
    }
}

TEST_F(BleUartTest, RetriesImmediatelyOnTransientNackCrcWithoutHardReset) {
    bsp::BleUart ble(&huart_, &hrtc_, tx_mutex_);
    g_active_ble = &ble;

    const uint8_t bthome_payload[] = {0x41u, 0xAAu};
    uint8_t tx_frame[BLE_BRIDGE_MAX_FRAME_LEN]{};
    const size_t tx_len =
        ble_bridge_encode(BLE_CMD_SEND_BTHOME, bthome_payload, sizeof(bthome_payload), tx_frame, sizeof(tx_frame));

    // Attempt 1: READY + NACK(ERR_CRC)
    g_rx_stream.push_back(BLE_BRIDGE_READY_BYTE);
    const uint8_t nack_payload[2] = {BLE_CMD_SEND_BTHOME, BLE_ERR_CRC};
    pushEncodedFrame(BLE_RSP_NACK, nack_payload, sizeof(nack_payload));

    // Attempt 2: READY + ACK(OK)
    g_rx_stream.push_back(BLE_BRIDGE_READY_BYTE);
    const uint8_t ack_payload[2] = {BLE_CMD_SEND_BTHOME, BLE_STATUS_OK};
    pushEncodedFrame(BLE_RSP_ACK, ack_payload, sizeof(ack_payload));

    EXPECT_TRUE(ble.transmitFrame(tx_frame, tx_len));
    EXPECT_EQ(ble.txErrorCount(), 1u);
    EXPECT_EQ(ble.resetCount(), 0u);
}

TEST_F(BleUartTest, TriggersHardResetAfterTwoConsecutiveFailuresAndRecovers) {
    bsp::BleUart ble(&huart_, &hrtc_, tx_mutex_);
    g_active_ble = &ble;

    const uint8_t bthome_payload[] = {0x41u, 0x55u};
    uint8_t tx_frame[BLE_BRIDGE_MAX_FRAME_LEN]{};
    const size_t tx_len =
        ble_bridge_encode(BLE_CMD_SEND_BTHOME, bthome_payload, sizeof(bthome_payload), tx_frame, sizeof(tx_frame));

    // Call 1: no READY -> timeout (failure #1, no reset yet, abort called)
    EXPECT_FALSE(ble.transmitFrame(tx_frame, tx_len));
    EXPECT_EQ(ble.txErrorCount(), 1u);
    EXPECT_EQ(ble.resetCount(), 0u);
    EXPECT_GE(HAL_UART_AbortReceive_fake.call_count, 1u);

    // Call 2: first attempt times out (failure #2 -> triggers hardReset()), recovery attempt succeeds!
    g_inject_timeout_once = true;

    g_rx_stream.push_back(BLE_BRIDGE_READY_BYTE);
    const uint8_t ack_payload[2] = {BLE_CMD_SEND_BTHOME, BLE_STATUS_OK};
    pushEncodedFrame(BLE_RSP_ACK, ack_payload, sizeof(ack_payload));

    EXPECT_TRUE(ble.transmitFrame(tx_frame, tx_len));
    EXPECT_EQ(ble.resetCount(), 1u);
    EXPECT_EQ(ble.txErrorCount(), 2u);
}

TEST_F(BleUartTest, CapturesEarlyAckBytesArrivingDuringTxAndRecoversFromOverrunGlitch) {
    bsp::BleUart ble(&huart_, &hrtc_, tx_mutex_);
    g_active_ble = &ble;

    const uint8_t bthome_payload[] = {0x41u, 0x01u};
    uint8_t tx_frame[BLE_BRIDGE_MAX_FRAME_LEN]{};
    const size_t tx_len =
        ble_bridge_encode(BLE_CMD_SEND_BTHOME, bthome_payload, sizeof(bthome_payload), tx_frame, sizeof(tx_frame));

    // Simulate power-up ORE glitch + READY + entire ACK frame arriving inside DMA TX ISR window
    HAL_UART_Transmit_DMA_fake.custom_fake = [](UART_HandleTypeDef*, const uint8_t* data, uint16_t size) -> HAL_StatusTypeDef {
        g_last_tx.assign(data, data + size);
        // Deliver an error glitch followed by the entire ACK frame BEFORE receiveResponse() is even called
        g_active_ble->onRxErrorFromIsr();
        const uint8_t ack_payload[2] = {BLE_CMD_SEND_BTHOME, BLE_STATUS_OK};
        uint8_t ack_frame[BLE_BRIDGE_MAX_FRAME_LEN]{};
        const size_t n = ble_bridge_encode(BLE_RSP_ACK, ack_payload, sizeof(ack_payload), ack_frame, sizeof(ack_frame));
        for (size_t i = 0u; i < n; ++i) {
            *g_armed_rx_ptr = ack_frame[i];
            g_active_ble->onRxCompleteFromIsr();
        }
        return HAL_OK;
    };

    g_rx_stream.push_back(BLE_BRIDGE_READY_BYTE);
    EXPECT_TRUE(ble.transmitFrame(tx_frame, tx_len));
    EXPECT_EQ(ble.txErrorCount(), 0u);
    EXPECT_EQ(ble.resetCount(), 0u);
}

TEST_F(BleUartTest, QueryModuleInfoParsesNrfFirmwareVersionAndFactoryMac) {
    bsp::BleUart ble(&huart_, &hrtc_, tx_mutex_);
    g_active_ble = &ble;

    g_rx_stream.push_back(BLE_BRIDGE_READY_BYTE);
    const uint8_t info_payload[BLE_RSP_INFO_PAYLOAD_LEN] = {
        1u, 2u, 0u, 0xD4u, 0x11u, 0x22u, 0x33u, 0x44u, 0x55u
    };
    pushEncodedFrame(BLE_RSP_INFO, info_payload, sizeof(info_payload));

    domain::ports::BleModuleInfo info{};
    ASSERT_TRUE(ble.queryModuleInfo(info));
    EXPECT_EQ(info.fw_major, 1u);
    EXPECT_EQ(info.fw_minor, 2u);
    EXPECT_EQ(info.fw_patch, 0u);
    EXPECT_EQ(info.mac[0], 0xD4u);
    EXPECT_EQ(info.mac[5], 0x55u);

    // Verify GET_INFO command frame was sent
    ble_bridge_frame_t sent{};
    ASSERT_EQ(ble_bridge_decode(g_last_tx.data(), g_last_tx.size(), &sent), BLE_DECODE_OK);
    EXPECT_EQ(sent.cmd, BLE_CMD_GET_INFO);
    EXPECT_EQ(sent.len, 0u);
}

} // namespace
