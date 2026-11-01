#include "soil_sens.h"
#include "main.h"
#include "cmsis_os.h"
#include "../System/helpers.h"

extern ADC_HandleTypeDef hadc1;

void hum_get_p(sensor_handle_t *sensor, uint16_t raw_val){
	sensor->hum_raw = raw_val;

	// Sanity check to avoid inverted calibration or division by zero
	if (sensor->calib_max <= sensor->calib_min) {
		sensor->calib_min = 1400;
		sensor->calib_max = 4065;
	}

	if(raw_val <= sensor->calib_min){
		sensor->hum_p = 100;
		return;
	}
	if(raw_val >= sensor->calib_max){
		sensor->hum_p = 0;
		return;
	}

	uint32_t numerator = (sensor->calib_max - raw_val) * 100;
	uint32_t denominator = (sensor->calib_max - sensor->calib_min);

	if (denominator == 0) {
		sensor->hum_p = 0;
	    return;
	}

	sensor->hum_p = (uint8_t)(numerator / denominator);
}

uint16_t watering_point_get_raw(sensor_handle_t *sensor){
	uint16_t range = sensor->calib_max - sensor->calib_min;

	uint16_t raw_val = sensor->calib_max - (((uint32_t)sensor->watering_point * range) / 100);

	return raw_val;
}

uint16_t SoilSens_ReadRawFiltered(void) {
	// 1. Power up capacitive sensor
	Sensors_PowerUp();

	// 2. CRITICAL: Wait 35ms for the sensor oscillator & filter capacitor to stabilize!
	osDelay(35);

	// Ensure ADC1 is configured for Channel 7
	ADC_ChannelConfTypeDef sConfig = {0};
	sConfig.Channel = ADC_CHANNEL_7;
	sConfig.Rank = ADC_REGULAR_RANK_1;
	sConfig.SamplingTime = ADC_SAMPLETIME_41CYCLES_5;
	HAL_ADC_ConfigChannel(&hadc1, &sConfig);

	// 3. Take 16 ADC samples for noise immunity
	uint32_t sum = 0;
	uint8_t valid_reads = 0;
	for (int i = 0; i < 16; i++) {
		HAL_ADC_Start(&hadc1);
		if (HAL_ADC_PollForConversion(&hadc1, 10) == HAL_OK) {
			sum += HAL_ADC_GetValue(&hadc1);
			valid_reads++;
		}
	}

	// 4. Power down sensor to conserve battery
	Sensors_PowerDown();

	if (valid_reads > 0) {
		return (uint16_t)(sum / valid_reads);
	}
	return 0;
}

void SoilSens_Update(sensor_handle_t *sensor) {
	uint16_t raw = SoilSens_ReadRawFiltered();
	hum_get_p(sensor, raw);
}

sensor_handle_t sensor = {
	.hum_raw = 0,				//	raw ADC sensor value
	.hum_p = 0,					//	ADC value converted to 0-100 scale
	.calib_min = 1400,
	.calib_max = 4065,
	.watering_point = 30,
	.watering_time = 3,
	.last_watering = 0,
};
