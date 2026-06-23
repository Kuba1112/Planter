/**
 * @file    watering.h
 * @brief   Module responsible for capacitive soil humidity sensor
 * @details All functionalities related to reading sensors analog values
 *
 *
 */
#ifndef SRC_WATERING_H_
#define SRC_WATERING_H_

// ---------------------------------------------- includes ----------------------------------------
#include <stdint.h>
#include "LCD_Lib.h"


// ---------------------------------------------- types -------------------------------------------
typedef struct{

	uint16_t hum_raw;			//	raw ADC sensor value

	uint8_t hum_p;				//	ADC value converted to 0-100 scale

	uint16_t calib_min;			//	min raw ADC sensor value - well-watered soil
	uint16_t calib_max;			//	max raw ADC sensor value - dry soil

	uint8_t watering_point;		//	sensor value that triggers watering PERCENT

	uint8_t watering_time;		//	length of pump trigger [s]

	uint32_t last_watering;		//	timestamp from last watering event

} sensor_handle_t;

// ---------------------------------------------- variables ---------------------------------------
extern sensor_handle_t sensor;

// ---------------------------------------------- functions ---------------------------------------
void hum_get_p(sensor_handle_t *sensor, uint16_t raw_val);

uint16_t watering_point_get_raw(sensor_handle_t *sensor);

void Watering_StartProcedure(sensor_handle_t *sens, lcd_handle_t *lcd);

#endif /* SRC_WATERING_H_ */
