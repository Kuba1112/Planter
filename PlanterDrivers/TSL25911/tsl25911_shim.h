#ifndef TSL25911_SHIM_H_
#define TSL25911_SHIM_H_

#include <stdint.h>

int8_t tsl25911_i2c_write_reg_shim(uint8_t dev_addr, uint8_t reg, uint8_t data);
int8_t tsl25911_i2c_read_reg_shim(uint8_t dev_addr, uint8_t reg, uint8_t *data, uint16_t len);
void tsl25911_delay_shim(uint32_t ms);

#endif /* TSL25911_SHIM_H_ */
