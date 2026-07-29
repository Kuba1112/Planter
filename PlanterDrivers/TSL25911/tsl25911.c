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
    
    // Power ON and enable ALS
    if (tsl25911_i2c_write_reg_shim(sensor->i2c_address, TSL25911_CMD_BIT | TSL25911_REG_ENABLE, TSL25911_PON | TSL25911_AEN) != 0) {
        return TSL_ERR_I2C;
    }
    
    sensor->is_initialized = 1;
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
    
    // Simple lux calculation (approximation based on datasheet formula for medium gain, 100ms)
    float cpl = (100.0f * 25.0f) / 408.0f; 
    float lux1 = ((float)sensor->ch0 - (1.64f * (float)sensor->ch1)) / cpl;
    float lux2 = ((0.59f * (float)sensor->ch0) - (0.86f * (float)sensor->ch1)) / cpl;
    
    float lux = (lux1 > lux2) ? lux1 : lux2;
    if (lux < 0.0f) {
        lux = 0.0f;
    }
    sensor->lux = lux;
    
    return TSL_OK;
}
