#ifndef TSL25911_H_
#define TSL25911_H_

#include <stdint.h>

#define TSL25911_I2C_ADDR 0x29

// Commands
#define TSL25911_CMD_BIT 0xA0

// Registers
#define TSL25911_REG_ENABLE 0x00
#define TSL25911_REG_CONTROL 0x01
#define TSL25911_REG_ID 0x12
#define TSL25911_REG_C0DATAL 0x14
#define TSL25911_REG_C0DATAH 0x15
#define TSL25911_REG_C1DATAL 0x16
#define TSL25911_REG_C1DATAH 0x17

// Enable register bits
#define TSL25911_PON 0x01
#define TSL25911_AEN 0x02

// Integration time and gain defaults for CONTROL
#define TSL25911_INT_TIME_100MS 0x00
#define TSL25911_GAIN_MED 0x10 // 25x

typedef struct {
    uint8_t i2c_address;
    uint8_t is_initialized;
    uint16_t ch0;
    uint16_t ch1;
    uint32_t lux;
} tsl_handle_t;

typedef enum {
    TSL_OK = 0x00,
    TSL_ERR_I2C = 0x01,
    TSL_ERR_ID = 0x02,
    TSL_ERR_INIT = 0x03
} tsl_status_t;

tsl_status_t tsl_Init(tsl_handle_t *sensor);
tsl_status_t tsl_PowerUp(tsl_handle_t *sensor);
tsl_status_t tsl_PowerDown(tsl_handle_t *sensor);
tsl_status_t tsl_ReadData(tsl_handle_t *sensor);

#endif /* TSL25911_H_ */
