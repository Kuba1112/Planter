#include "air_sens.h"
#include "sht4x_shim.h"

sht_handle_t sht4x = {
	.i2c_address = 0x44,

	.tempCx100 = 0,
	.air_hum = 0,

	.is_initialized = 0
};

void AirSens_Init(void) {
	sht_Init(&sht4x);
}

void AirSens_ReadValues(void) {
	if (sht4x.is_initialized) {
		sht_ForceMeasurement(&sht4x);
		sht4x_delay_shim(&sht4x, 10);
		sht_ReadData(&sht4x);
	}
}
