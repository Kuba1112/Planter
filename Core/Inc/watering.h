/*
 * support_functions.h
 *
 *  Created on: Apr 8, 2026
 *      Author: kubal
 */

#ifndef SRC_WATERING_H_
#define SRC_WATERING_H_

#include <stdint.h>
#include "main.h"

typedef struct{

	uint16_t hum_raw;			//	raw ADC sensor value

	uint8_t hum_p;				//	ADC value converted to 0-100 scale

	uint16_t calib_min;			//	min raw ADC sensor value - well-watered soil
	uint16_t calib_max;			//	max raw ADC sensor value - dry soil

	uint8_t watering_point;		//	sensor value that triggers watering PERCENT

	uint8_t watering_time;		//	length of pump trigger [s]

} sensor_handle_t;


void hum_get_p(sensor_handle_t *sensor, uint16_t raw_val);
uint16_t watering_point_get_raw(sensor_handle_t *sensor);

void Pump_On(sensor_handle_t *sensor);


extern sensor_handle_t sensor;

#endif /* SRC_WATERING_H_ */
