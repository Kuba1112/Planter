#ifndef BME280_SHIM_H_
#define BME280_SHIM_H_

#include <stdint.h>

int8_t bme280_i2c_read_shim(void *dptr, uint8_t dev_addr, uint16_t reg_addr, uint8_t *data, uint16_t len);
int8_t bme280_i2c_write_shim(void *dptr, uint8_t dev_addr, uint16_t reg_addr, uint8_t *data, uint16_t len);
void bme280_delay_shim(void *dptr, uint32_t ms);

#endif /* BME280_SHIM_H_ */
