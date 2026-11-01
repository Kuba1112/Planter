#include "light_sens.h"
#include "cmsis_os.h"

tsl_handle_t tsl25911 = {
	.i2c_address = 0x29,
	.is_initialized = 0
};

void LightSens_Init(void) {
	tsl_Init(&tsl25911);
}

void LightSens_ReadValues(void) {
	if (tsl25911.is_initialized) {
		tsl_PowerUp(&tsl25911);
		
		uint32_t samples[3];
		for (int i = 0; i < 3; i++) {
			// Wait 120ms for 100ms integration cycle to complete
			osDelay(120);
			tsl_ReadData(&tsl25911);
			samples[i] = tsl25911.lux;
		}

		tsl_PowerDown(&tsl25911);

		// 3-point Median Filter (sort 3 samples and select the middle value)
		// Completely rejects transient shadows (person walking by) or momentary light flashes
		if (samples[0] > samples[1]) {
			uint32_t t = samples[0]; samples[0] = samples[1]; samples[1] = t;
		}
		if (samples[1] > samples[2]) {
			uint32_t t = samples[1]; samples[1] = samples[2]; samples[2] = t;
		}
		if (samples[0] > samples[1]) {
			uint32_t t = samples[0]; samples[0] = samples[1]; samples[1] = t;
		}

		// Median is at samples[1]
		tsl25911.lux = samples[1];
	}
}
