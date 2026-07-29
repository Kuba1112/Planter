#ifndef SHT4X_SHIM_H_
#define SHT4X_SHIM_H_

#include <stdint.h>

int8_t sht4x_i2c_write_cmd_shim(void *dptr, uint8_t dev_addr, uint8_t cmd);
int8_t sht4x_i2c_read_data_shim(void *dptr, uint8_t dev_addr, uint8_t *data, uint16_t len);
void sht4x_delay_shim(void *dptr, uint32_t ms);

#endif /* SHT4X_SHIM_H_ */
