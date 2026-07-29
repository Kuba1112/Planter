#include "light_sens.h"

tsl_handle_t tsl25911 = {
	.i2c_address = 0x29,
	.is_initialized = 0
};

void LightSens_Init(void) {
	tsl_Init(&tsl25911);
}

void LightSens_ReadValues(void) {
	if (tsl25911.is_initialized) {
		tsl_ReadData(&tsl25911);
	}
}
