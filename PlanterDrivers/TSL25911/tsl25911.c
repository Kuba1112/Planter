#include "tsl25911.h"
#include "tsl25911_shim.h"

tsl_status_t tsl_Init(tsl_handle_t *sensor) {
    uint8_t id = 0;
    
    // Read ID to verify device
    if (tsl25911_i2c_read_reg_shim(sensor->i2c_address, TSL25911_CMD_BIT | TSL25911_REG_ID, &id, 1) != 0) {
        return TSL_ERR_I2C;
    }
    
    // TSL2591 has ID 0x50
    if (id != 0x50) {
        return TSL_ERR_ID;
    }
    
    // Configure CONTROL (gain and integration time)
    if (tsl25911_i2c_write_reg_shim(sensor->i2c_address, TSL25911_CMD_BIT | TSL25911_REG_CONTROL, TSL25911_GAIN_MED | TSL25911_INT_TIME_100MS) != 0) {
        return TSL_ERR_I2C;
    }
    sensor->is_initialized = 1;
    return TSL_OK;
}

tsl_status_t tsl_PowerUp(tsl_handle_t *sensor) {
    if (!sensor->is_initialized) return TSL_ERR_INIT;
    
    // Power ON and enable ALS
    if (tsl25911_i2c_write_reg_shim(sensor->i2c_address, TSL25911_CMD_BIT | TSL25911_REG_ENABLE, TSL25911_PON | TSL25911_AEN) != 0) {
        return TSL_ERR_I2C;
    }
    return TSL_OK;
}

tsl_status_t tsl_PowerDown(tsl_handle_t *sensor) {
    if (!sensor->is_initialized) return TSL_ERR_INIT;
    
    // Power OFF and disable ALS
    if (tsl25911_i2c_write_reg_shim(sensor->i2c_address, TSL25911_CMD_BIT | TSL25911_REG_ENABLE, 0x00) != 0) {
        return TSL_ERR_I2C;
    }
    return TSL_OK;
}

tsl_status_t tsl_ReadData(tsl_handle_t *sensor) {
    if (!sensor->is_initialized) return TSL_ERR_INIT;
    
    uint8_t buffer[4];
    
    // Read 4 bytes starting from C0DATAL
    if (tsl25911_i2c_read_reg_shim(sensor->i2c_address, TSL25911_CMD_BIT | TSL25911_REG_C0DATAL, buffer, 4) != 0) {
        return TSL_ERR_I2C;
    }
    
    sensor->ch0 = (buffer[1] << 8) | buffer[0];
    sensor->ch1 = (buffer[3] << 8) | buffer[2];
    
    // Simple lux calculation in fixed point (approximation based on datasheet formula for medium gain, 100ms)
    // cpl = (100 * 25) / 408 = 6.12745
    int32_t lux1 = ((int32_t)sensor->ch0 * 1000 - (int32_t)sensor->ch1 * 1640) / 6127;
    int32_t lux2 = ((int32_t)sensor->ch0 * 590 - (int32_t)sensor->ch1 * 860) / 6127;
    
    int32_t lux = (lux1 > lux2) ? lux1 : lux2;
    if (lux < 0) {
        lux = 0;
    }
    sensor->lux = (uint32_t)lux;
    
    return TSL_OK;
}
