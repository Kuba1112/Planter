#ifndef SH1106_SHIM_H_
#define SH1106_SHIM_H_

#include <stdint.h>

int8_t sh1106_i2c_write_shim(void *dptr, uint8_t dev_addr, uint16_t reg_addr, uint8_t *data, uint16_t len);
void sh1106_delay_shim(void *dptr, uint32_t ms);

#endif /* SH1106_SHIM_H_ */
