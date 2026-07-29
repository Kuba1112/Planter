#include "sht4x.h"
#include "sht4x_shim.h"

static uint8_t crc8(const uint8_t *data, int len) {
    uint8_t crc = 0xFF;
    for (int j = len; j; --j) {
        crc ^= *data++;
        for (int i = 8; i; --i) {
            crc = (crc & 0x80) ? (crc << 1) ^ 0x31 : (crc << 1);
        }
    }
    return crc;
}

sht_status_t sht_Init(sht_handle_t *sensor) {
    // SHT4x doesn't require complex initialization like BME280.
    // We can do a soft reset just to be sure.
    uint8_t cmd = 0x94; // soft reset
    if (sht4x_i2c_write_cmd_shim(sensor, sensor->i2c_address, cmd) != 0) {
        return SHT_ERR_I2C;
    }
    
    sht4x_delay_shim(sensor, 10);
    
    sensor->is_initialized = 1;
    return SHT_OK;
}

sht_status_t sht_ForceMeasurement(sht_handle_t *sensor) {
    uint8_t cmd = 0xFD; // measure T & RH with high precision
    if (sht4x_i2c_write_cmd_shim(sensor, sensor->i2c_address, cmd) != 0) {
        return SHT_ERR_I2C;
    }
    return SHT_OK;
}

sht_status_t sht_ReadData(sht_handle_t *sensor) {
    uint8_t buffer[6];
    
    if (sht4x_i2c_read_data_shim(sensor, sensor->i2c_address, buffer, 6) != 0) {
        return SHT_ERR_I2C;
    }
    
    // Check CRC
    if (crc8(&buffer[0], 2) != buffer[2] || crc8(&buffer[3], 2) != buffer[5]) {
        return SHT_ERR_CRC;
    }
    
    uint32_t t_ticks = ((uint32_t)buffer[0] << 8) | buffer[1];
    uint32_t rh_ticks = ((uint32_t)buffer[3] << 8) | buffer[4];
    
    // T = -45 + 175 * S_T / (2^16 - 1)
    // T_x100 = -4500 + 17500 * S_T / 65535
    sensor->tempCx100 = -4500 + (int32_t)((17500LL * t_ticks) / 65535LL);
    
    // RH = -6 + 125 * S_RH / (2^16 - 1)
    int32_t rh = -6 + (int32_t)((125LL * rh_ticks) / 65535LL);
    if (rh > 100) rh = 100;
    if (rh < 0) rh = 0;
    
    sensor->air_hum = (uint8_t)rh;
    
    return SHT_OK;
}
