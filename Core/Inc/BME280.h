/**
 * @file    BME280.h
 * @brief   BME280 temperature & air humidity sensor module - simple init and read the values functions
 * @details Contains portable sensor driver, sensor handle requires pointer to HAL i2c and delay functions
 *
 */
#ifndef SRC_BME280_H_
#define SRC_BME280_H_

// ---------------------------------------------- includes ----------------------------------------
#include <stdint.h>

// ---------------------------------------------- defines -----------------------------------------


// ---------------------------------------------- types -------------------------------------------

/*	Pointer to i2c read/write HAL functions */
typedef int8_t (*bme_ReadPtr)(uint8_t dev_addr, uint16_t reg_addr, uint8_t *data, uint16_t len);
typedef int8_t (*bme_WritePtr)(uint8_t dev_addr, uint16_t reg_addr, uint8_t *data, uint16_t len);
/* 	Delay function pointer         */
typedef void(*bme_Delay)(uint32_t delay);

//		MEASUREMENT CONFIGURATION PARAMETERS
typedef struct {
	//	temperature callibration variables
	uint16_t dig_T1;
	int16_t  dig_T2;
	int16_t  dig_T3;

	//	humidity callibration variables
	uint8_t  dig_H1;
	int16_t  dig_H2;
	uint8_t  dig_H3;
	int16_t  dig_H4;
	int16_t  dig_H5;
	int8_t   dig_H6;

	int32_t t_fine;

	uint8_t period;
} bme_config_t;

//		SENSOR MAIN HANDLE
typedef struct{
	uint8_t i2c_address;			// sensors' I2C address

	bme_ReadPtr read_reg;			// pointer to register read function
	bme_WritePtr write_reg;			// pointer to register write function

	bme_Delay delay_ms;				// pointer to delay function

	bme_config_t config;			// sensors' settings


	int32_t tempCx100;				// temperature saved in integer type (real temp is devided by 100)

	uint8_t air_hum;				// relative air humidity (0-100)

	uint8_t is_initialized;			// is sensor set up flag
} bme_handle_t;

//		STATE DEFINITION
typedef enum {
	BME_OK       	= 0x00,
	BME_ERR_I2C  	= 0x01,
	BME_ERR_MEAS  = 0x02,
	BME_ERR_INIT 	= 0x03,
	BME_BUSY		= 0x04
} bme_status_t;

// ---------------------------------------------- variables ---------------------------------------
extern bme_handle_t bme280;

// ---------------------------------------------- functions ---------------------------------------
/* Sensor API */
bme_status_t bme_Init(bme_handle_t *sensor);
bme_status_t bme_ReadTemp(bme_handle_t *sensor);
bme_status_t bme_ReadHum(bme_handle_t *sensor);
bme_status_t bme_ForceMeasurement(bme_handle_t *sensor);

#endif /* SRC_BME280_H_ */
