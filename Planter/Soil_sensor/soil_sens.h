#ifndef SOIL_SENS_H_
#define SOIL_SENS_H_

#include <stdint.h>

typedef struct{
	uint16_t hum_raw;			//	raw ADC sensor value
	uint8_t hum_p;				//	ADC value converted to 0-100 scale
	uint16_t calib_min;			//	min raw ADC sensor value - well-watered soil
	uint16_t calib_max;			//	max raw ADC sensor value - dry soil
	uint8_t watering_point;		//	sensor value that triggers watering PERCENT
	uint8_t watering_time;		//	length of pump trigger [s]
	uint8_t plant_index;		//	selected plant profile index
	uint32_t last_watering;		//	timestamp from last watering event
} sensor_handle_t;

extern sensor_handle_t sensor;

void hum_get_p(sensor_handle_t *sensor, uint16_t raw_val);
uint16_t watering_point_get_raw(sensor_handle_t *sensor);
uint16_t SoilSens_ReadRawFiltered(void);
void SoilSens_Update(sensor_handle_t *sensor);

#endif /* SOIL_SENS_H_ */
