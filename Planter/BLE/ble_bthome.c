#include "ble_bthome.h"
#include "../Crypto/aes_ccm.h"
#include "../System/helpers.h"
#include "../Soil_sensor/soil_sens.h"
#include <string.h>
#include "bthome_secrets.h"

extern UART_HandleTypeDef huart1;
extern RTC_HandleTypeDef hrtc;
extern sensor_handle_t sensor;

// 128-bit BTHome bindkey. Not stored in the sources: it comes from .env (or the
// BTHOME_BINDKEY environment variable) via the CMake-generated bthome_secrets.h.
const uint8_t BTHOME_BINDKEY[16] = BTHOME_BINDKEY_BYTES;

// BLE MAC Address used in Nonce (e.g. E8:E1:E2:01:02:03)
const uint8_t BTHOME_DEVICE_MAC[6] = {
    0xE8, 0xE1, 0xE2, 0x01, 0x02, 0x03
};

static uint8_t ble_tx_buffer[BLE_MAX_PAYLOAD_SIZE];
static volatile uint8_t ble_tx_busy = 0;
static uint32_t s_bthome_counter = 0;
static uint32_t s_bthome_flash_epoch = 0;

static uint8_t Calculate_CRC8(const uint8_t *data, uint8_t len) {
    uint8_t crc = 0x00;
    for (uint8_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (uint8_t j = 0; j < 8; j++) {
            if (crc & 0x80) {
                crc = (crc << 1) ^ 0x07;
            } else {
                crc <<= 1;
            }
        }
    }
    return crc;
}

uint32_t BLE_GetSavedFlashEpoch(void) {
    return s_bthome_flash_epoch;
}

void BLE_SaveCounterEpochToFlash(uint32_t epoch_val) {
    s_bthome_flash_epoch = epoch_val;
    Save_To_Flash(&sensor);
}

void BLE_EnableUART(uint8_t enable) {
    if (enable) {
        HAL_GPIO_WritePin(RF_UART_PD_GPIO_Port, RF_UART_PD_Pin, GPIO_PIN_SET);
    } else {
        HAL_GPIO_WritePin(RF_UART_PD_GPIO_Port, RF_UART_PD_Pin, GPIO_PIN_RESET);
    }
}

void BLE_WakeupModule(void) {
    // 5ms Active-High pulse on RF_WAKEUP (nRF52 GPIO DETECT wakes from System OFF)
    HAL_GPIO_WritePin(RF_WAKEUP_GPIO_Port, RF_WAKEUP_Pin, GPIO_PIN_SET);
    osDelay(5);
    HAL_GPIO_WritePin(RF_WAKEUP_GPIO_Port, RF_WAKEUP_Pin, GPIO_PIN_RESET);

    // Waking from System OFF is a full reset: the module must boot Zephyr before it
    // starts polling the UART (it then waits up to 800 ms for the frame). Sending the
    // frame any earlier means it is transmitted while the module is still booting.
    osDelay(200);
}

void BLE_HardReset(void) {
    // Active-Low reset pulse on RF_RST (PB14)
    HAL_GPIO_WritePin(RF_RST_GPIO_Port, RF_RST_Pin, GPIO_PIN_RESET);
    osDelay(10);
    HAL_GPIO_WritePin(RF_RST_GPIO_Port, RF_RST_Pin, GPIO_PIN_SET);
    osDelay(10);
}

void BLE_Init(void) {
    ble_tx_busy = 0;

    // Set default safe states: RF_RST HIGH (no reset), RF_WAKEUP LOW (sleep), RF_UART_PD LOW (isolated)
    HAL_GPIO_WritePin(RF_RST_GPIO_Port, RF_RST_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(RF_WAKEUP_GPIO_Port, RF_WAKEUP_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(RF_UART_PD_GPIO_Port, RF_UART_PD_Pin, GPIO_PIN_RESET);

    // Enable access to RTC Backup domain registers
    HAL_PWR_EnableBkUpAccess();

    // 1. Read persistent counter from Backup Registers BKP_DR1 & BKP_DR2
    uint32_t count_high = HAL_RTCEx_BKUPRead(&hrtc, RTC_BKP_DR1);
    uint32_t count_low  = HAL_RTCEx_BKUPRead(&hrtc, RTC_BKP_DR2);
    uint32_t bkp_counter = (count_high << 16) | (count_low & 0xFFFF);

    // 2. Read saved Flash counter epoch (4-byte aligned address FLASH_ADDR_BLE_COUNTER)
    uint32_t flash_counter = *(__IO uint32_t*)FLASH_ADDR_BLE_COUNTER;
    if (flash_counter == 0xFFFFFFFF) {
        flash_counter = 0;
    }

    // 3. Determine if this is a warm boot (BKP intact) or cold boot (power lost)
    if (bkp_counter > flash_counter && bkp_counter != 0) {
        // Normal warm boot / STOP wakeup: BKP registers are valid
        s_bthome_counter = bkp_counter;
        s_bthome_flash_epoch = (flash_counter > s_bthome_counter) ? flash_counter : (s_bthome_counter + BTHOME_COUNTER_EPOCH_STEP);
    } else {
        // Cold boot (battery replaced or full discharge):
        // Jump counter ahead by one full epoch beyond the last flash-recorded value
        // to guarantee strict monotonicity so Home Assistant never drops packets!
        s_bthome_counter = flash_counter + BTHOME_COUNTER_EPOCH_STEP;
        s_bthome_flash_epoch = s_bthome_counter + BTHOME_COUNTER_EPOCH_STEP;

        // Save new counter to BKP registers
        HAL_RTCEx_BKUPWrite(&hrtc, RTC_BKP_DR1, (uint32_t)((s_bthome_counter >> 16) & 0xFFFF));
        HAL_RTCEx_BKUPWrite(&hrtc, RTC_BKP_DR2, (uint32_t)(s_bthome_counter & 0xFFFF));

        // Immediately persist next epoch boundary to Flash
        BLE_SaveCounterEpochToFlash(s_bthome_flash_epoch);
    }
}

uint32_t BLE_GetNextCounter(void) {
    s_bthome_counter++;

    // Persist counter to battery-backed Backup Registers
    HAL_PWR_EnableBkUpAccess();
    HAL_RTCEx_BKUPWrite(&hrtc, RTC_BKP_DR1, (uint32_t)((s_bthome_counter >> 16) & 0xFFFF));
    HAL_RTCEx_BKUPWrite(&hrtc, RTC_BKP_DR2, (uint32_t)(s_bthome_counter & 0xFFFF));

    // When the counter crosses the epoch boundary, record the next epoch in Flash
    if (s_bthome_counter >= s_bthome_flash_epoch) {
        s_bthome_flash_epoch = s_bthome_counter + BTHOME_COUNTER_EPOCH_STEP;
        BLE_SaveCounterEpochToFlash(s_bthome_flash_epoch);
    }

    return s_bthome_counter;
}

static uint8_t s_nonce[BTHOME_NONCE_LEN];
static uint8_t s_raw_payload[BLE_MAX_PAYLOAD_SIZE];
static uint8_t s_mic[BTHOME_MIC_LEN];
static uint8_t s_bthome_adv[BLE_MAX_PAYLOAD_SIZE];

void BLE_SendBTHomePacket(int16_t tempCx100, uint8_t air_hum_p, uint8_t soil_hum_p, uint8_t battery_p) {
    // If a previous transmission is still ongoing, wait briefly
    BLE_WaitForTxComplete(10);

    // 1. Get next strictly monotonic counter for Replay Attack protection
    uint32_t counter = BLE_GetNextCounter();

    // 2. Construct 13-byte Nonce according to BTHome v2 spec
    // Bytes 0..5: MAC Address
    memcpy(&s_nonce[0], BTHOME_DEVICE_MAC, 6);
    // Bytes 6..7: BTHome Service UUID (0xFCD2 in little-endian -> 0xD2, 0xFC)
    s_nonce[6] = 0xD2;
    s_nonce[7] = 0xFC;
    // Byte 8: BTHome Header (0x41 = Encrypted V2)
    s_nonce[8] = BTHOME_HEADER_V2_ENCRYPTED;
    // Bytes 9..12: 4-byte Counter in little-endian
    s_nonce[9]  = (uint8_t)(counter & 0xFF);
    s_nonce[10] = (uint8_t)((counter >> 8) & 0xFF);
    s_nonce[11] = (uint8_t)((counter >> 16) & 0xFF);
    s_nonce[12] = (uint8_t)((counter >> 24) & 0xFF);

    // 3. Construct raw sensor payload
    uint8_t raw_idx = 0;

    // Battery Level (0x01, 1 byte uint8, factor 1 %)
    s_raw_payload[raw_idx++] = BTHOME_ID_BATTERY;
    s_raw_payload[raw_idx++] = battery_p;

    // Temperature (0x02, 2 bytes signed int16, factor 0.01 °C)
    s_raw_payload[raw_idx++] = BTHOME_ID_TEMP;
    s_raw_payload[raw_idx++] = (uint8_t)(tempCx100 & 0xFF);
    s_raw_payload[raw_idx++] = (uint8_t)((tempCx100 >> 8) & 0xFF);

    // Air Humidity (0x03, 2 bytes uint16, factor 0.01 %)
    uint16_t air_hum_factor100 = (uint16_t)air_hum_p * 100;
    s_raw_payload[raw_idx++] = BTHOME_ID_HUMIDITY;
    s_raw_payload[raw_idx++] = (uint8_t)(air_hum_factor100 & 0xFF);
    s_raw_payload[raw_idx++] = (uint8_t)((air_hum_factor100 >> 8) & 0xFF);

    // Soil Moisture (0x14, 2 bytes uint16, factor 0.01 %)
    uint16_t soil_hum_factor100 = (uint16_t)soil_hum_p * 100;
    s_raw_payload[raw_idx++] = BTHOME_ID_SOIL_MOISTURE;
    s_raw_payload[raw_idx++] = (uint8_t)(soil_hum_factor100 & 0xFF);
    s_raw_payload[raw_idx++] = (uint8_t)((soil_hum_factor100 >> 8) & 0xFF);

    // 4. Encrypt payload in-place and generate 4-byte MIC using AES-128-CCM
    AES_CCM_Encrypt(BTHOME_BINDKEY, s_nonce, s_raw_payload, raw_idx, s_mic);

    // 5. Assemble final BTHome encrypted advertisement payload:
    // [Header 0x41] [Encrypted Payload (raw_idx bytes)] [Counter (4 bytes)] [MIC (4 bytes)]
    uint8_t adv_idx = 0;

    s_bthome_adv[adv_idx++] = BTHOME_HEADER_V2_ENCRYPTED;

    memcpy(&s_bthome_adv[adv_idx], s_raw_payload, raw_idx);
    adv_idx += raw_idx;

    s_bthome_adv[adv_idx++] = (uint8_t)(counter & 0xFF);
    s_bthome_adv[adv_idx++] = (uint8_t)((counter >> 8) & 0xFF);
    s_bthome_adv[adv_idx++] = (uint8_t)((counter >> 16) & 0xFF);
    s_bthome_adv[adv_idx++] = (uint8_t)((counter >> 24) & 0xFF);

    memcpy(&s_bthome_adv[adv_idx], s_mic, BTHOME_MIC_LEN);
    adv_idx += BTHOME_MIC_LEN;

    // 6. Build UART frame: [START_BYTE (0xAA)] [LEN] [BTHome Adv bytes...] [CRC8] [STOP_BYTE (0x55)]
    uint8_t tx_idx = 0;
    ble_tx_buffer[tx_idx++] = BLE_UART_START_BYTE;
    ble_tx_buffer[tx_idx++] = adv_idx;

    memcpy(&ble_tx_buffer[tx_idx], s_bthome_adv, adv_idx);
    tx_idx += adv_idx;

    uint8_t crc = Calculate_CRC8(s_bthome_adv, adv_idx);
    ble_tx_buffer[tx_idx++] = crc;
    ble_tx_buffer[tx_idx++] = BLE_UART_STOP_BYTE;

    // 7. Enable UART lines and send wakeup pulse to nRF52805
    BLE_EnableUART(1);
    BLE_WakeupModule();

    // 8. Start DMA transmission in Normal mode
    ble_tx_busy = 1;
    HAL_UART_Transmit_DMA(&huart1, ble_tx_buffer, tx_idx);

    // 9. Wait for transmission to complete
    BLE_WaitForTxComplete(10);

    // 10. Brief delay for nRF52 to parse & broadcast BLE advert, then isolate UART lines
    osDelay(3);
    BLE_EnableUART(0);
}

void BLE_WaitForTxComplete(uint32_t timeout_ms) {
    uint32_t start = HAL_GetTick();
    while ((huart1.gState != HAL_UART_STATE_READY || __HAL_UART_GET_FLAG(&huart1, UART_FLAG_TC) == RESET)) {
        if ((HAL_GetTick() - start) >= timeout_ms) {
            break;
        }
    }
    ble_tx_busy = 0;
}
