#include "air_sens.h"
#include "bme280_shim.h"

bme_handle_t bme280 = {
	.i2c_address = 0x76,

	.config = {
		.period = 10,
	},

	.tempCx100 = 0,
	.air_hum = 0,

	.is_initialized = 0
};

void AirSens_Init(void) {
	bme_Init(&bme280);
}

void AirSens_ReadValues(void) {
	if (bme280.is_initialized) {
		bme_ForceMeasurement(&bme280);
		bme280_delay_shim(&bme280, 20);
		bme_ReadTemp(&bme280);
		bme_ReadHum(&bme280);
	}
}
