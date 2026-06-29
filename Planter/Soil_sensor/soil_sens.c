#include "soil_sens.h"

void hum_get_p(sensor_handle_t *sensor, uint16_t raw_val){

	sensor->hum_raw = raw_val;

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

	sensor->hum_p = (uint16_t)(numerator / denominator);

}

uint16_t watering_point_get_raw(sensor_handle_t *sensor){
	uint16_t range = sensor->calib_max - sensor->calib_min;

	uint16_t raw_val = sensor->calib_max - (((uint32_t)sensor->watering_point * range) / 100);

	return raw_val;
}

sensor_handle_t sensor = {

	.hum_raw = 0,				//	raw ADC sensor value
	.hum_p = 0,					//	ADC value converted to 0-100 scale

	.calib_min = 0,
	.calib_max = 4095,

	.watering_point = 50,
	.watering_time = 3,

	.last_watering = 0,
};
