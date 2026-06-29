/**
 * @file    watering.h
 * @brief   Module responsible for capacitive soil humidity sensor and watering logic
 */
#ifndef SRC_WATERING_H_
#define SRC_WATERING_H_

// ---------------------------------------------- includes ----------------------------------------
#include <stdint.h>
#include "Lcd.h"
#include "soil_sens.h"

// ---------------------------------------------- functions ---------------------------------------
void Watering_StartProcedure(sensor_handle_t *sens, sh1106_handle_t *lcd);

#endif /* SRC_WATERING_H_ */
