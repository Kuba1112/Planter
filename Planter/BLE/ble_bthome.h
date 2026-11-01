/**
 * @file    ble_bthome.h
 * @brief   Encrypted BTHome v2 BLE telemetry packet encoder and UART transmitter for Nordic nRF52805
 */
#ifndef INC_BLE_BTHOME_H_
#define INC_BLE_BTHOME_H_

#include <stdint.h>
#include "main.h"

// -------------------------------------------------- BTHome v2 Definitions ----------------------------------------
#define BTHOME_HEADER_V2_UNENCRYPTED  0x40  // BTHome V2, non-encrypted
#define BTHOME_HEADER_V2_ENCRYPTED    0x41  // BTHome V2, AES-128-CCM encrypted

// Object IDs
#define BTHOME_ID_PACKET_ID           0x00  // Packet ID (1 byte)
#define BTHOME_ID_BATTERY             0x01  // Battery % (1 byte: uint8_t)
#define BTHOME_ID_TEMP                0x02  // Temperature (2 bytes: int16_t, factor 0.01 °C)
#define BTHOME_ID_HUMIDITY            0x03  // Humidity (2 bytes: uint16_t, factor 0.01 %)
#define BTHOME_ID_SOIL_MOISTURE       0x14  // Soil moisture (2 bytes: uint16_t, factor 0.01 %)

// -------------------------------------------------- UART Framing -------------------------------------------------
#define BLE_UART_START_BYTE           0xAA
#define BLE_UART_STOP_BYTE            0x55
#define BLE_MAX_PAYLOAD_SIZE          48

// -------------------------------------------------- Cryptography & Replay Attack ---------------------------------
// Bindkey: set BTHOME_BINDKEY in .env (see .env.example); enter the same key in Home Assistant
extern const uint8_t BTHOME_BINDKEY[16];

// BLE MAC address used in Nonce calculation (6 bytes, e.g. E8:E1:E2:01:02:03)
extern const uint8_t BTHOME_DEVICE_MAC[6];

// -------------------------------------------------- Hardware Control Prototypes -----------------------------------
/**
 * @brief  Initialize BLE subsystem, set initial pin states and restore counter
 */
void BLE_Init(void);

/**
 * @brief  Sends a 5ms wakeup pulse on RF_WAKEUP to wake nRF52805 from System OFF / ON
 */
void BLE_WakeupModule(void);

/**
 * @brief  Controls the RF_UART_PD pin to enable/isolate UART lines (0 µA in sleep)
 * @param  enable 1 to enable UART lines, 0 to power-down/isolate
 */
void BLE_EnableUART(uint8_t enable);

/**
 * @brief  Performs a hardware reset of the nRF52805 module via RF_RST pin
 */
void BLE_HardReset(void);

/**
 * @brief  Constructs an encrypted BTHome v2 frame, wakes module, and transmits via UART DMA
 * @param  tempCx100   Temperature in °C * 100 (e.g. 2350 = 23.50°C)
 * @param  air_hum_p   Air humidity in % (e.g. 55 = 55%)
 * @param  soil_hum_p  Soil moisture in % (e.g. 42 = 42%)
 * @param  battery_p   Battery level in % (0..100)
 */
void BLE_SendBTHomePacket(int16_t tempCx100, uint8_t air_hum_p, uint8_t soil_hum_p, uint8_t battery_p);

/**
 * @brief  Blocking wait for UART TX DMA transmission to complete (used before STOP mode)
 */
void BLE_WaitForTxComplete(uint32_t timeout_ms);

/**
 * @brief  Retrieves and increments the monotonic sequence counter for Replay Attack protection
 */
uint32_t BLE_GetNextCounter(void);

/**
 * @brief  Returns the target counter epoch saved to Flash
 */
uint32_t BLE_GetSavedFlashEpoch(void);

/**
 * @brief  Writes the target counter epoch to Flash memory safely
 */
void BLE_SaveCounterEpochToFlash(uint32_t epoch_val);

#define BTHOME_COUNTER_EPOCH_STEP  1000

#endif /* INC_BLE_BTHOME_H_ */
