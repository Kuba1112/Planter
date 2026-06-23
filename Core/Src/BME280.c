// --------------------------------------------------- includes ---------------------------------------------------
#include "BME280.h"

#include "stm32f1xx.h"
#include "Wrappers.h"

// -------------------------------------------------------- functions ----------------------------------------------

/* ---------------------------------------------------
 * ---------------STATIC FUNCTIONS -------------------
 * --------------------------------------------------- */

// Getting callibration data from the sensor and implementing BOSH equation for Celsius degrees
static bme_status_t read_cal_data(bme_handle_t *sensor){

	uint8_t calib_t[6];
	uint8_t h1;
	uint8_t calib_h[7];

	//	Temperature callibration
	if (sensor->read_reg(sensor->i2c_address, 0x88 , calib_t, 6) == 0){
		sensor->config.dig_T1 = (uint16_t)((calib_t[1] << 8) | calib_t[0]);
		sensor->config.dig_T2 = (int16_t) ((calib_t[3] << 8) | calib_t[2]);
		sensor->config.dig_T3 = (int16_t) ((calib_t[5] << 8) | calib_t[4]);
	}

	//	Humidity callibration
	if (sensor->read_reg(sensor->i2c_address, 0xA1 , &h1, 1) != 0) return BME_ERR_I2C;
	sensor->config.dig_H1 = h1;

	if (sensor->read_reg(sensor->i2c_address, 0xE1 , calib_h, 7) != 0) return BME_ERR_I2C;
	sensor->config.dig_H2 = (int16_t)((calib_h[1] << 8) | calib_h[0]);
	sensor->config.dig_H3 = calib_h[2];

	sensor->config.dig_H4 = (int16_t)((calib_h[3] << 4) | (calib_h[4] & 0x0F));
	sensor->config.dig_H5 = (int16_t)((calib_h[5] << 4) | (calib_h[4] >> 4));
	sensor->config.dig_H6 = (int8_t)calib_h[6];

	return BME_OK;
}

static bme_status_t sensor_wakeup(bme_handle_t *sensor){

	uint8_t config_data;
	//	CONFIG REGISTER 0xF5
	//	standby time 1000ms
	//	IIR Filter off
	//	SPI 3-wire off
	//	= 0xA0 value to the register
	config_data = 0xA0; if (sensor->write_reg(sensor->i2c_address, 0XF5, &config_data, 1) != 0) return BME_ERR_I2C;

	//	CTRL_HUM REGISTER 0xF2
	//	humidity oversampling x1
	//	needs to be saved before CTRL_MEAS!!!
	config_data = 0x01; if (sensor->write_reg(sensor->i2c_address, 0XF2, &config_data, 1) != 0) return BME_ERR_I2C;

	//	CTRL_MEAS REGISTER 0XF4
	//	temperature oversampling x1
	//	skip pressure measurement
	//	FORCED MODE
	//	= 0x23 value to the register
	config_data = 0x20; if (sensor->write_reg(sensor->i2c_address, 0XF4, &config_data, 1) != 0) return BME_ERR_I2C;

	return BME_OK;
}

//Temperature data is in three 8bit registers
static bme_status_t read_raw_temp(bme_handle_t *sensor, int32_t *raw_temperature){

	uint8_t buffer[3];

	if (sensor->read_reg(sensor->i2c_address, 0xFA , buffer, 3) == 0){		//	SUM BITS UP FOR TEMPERATURE READ
		*raw_temperature = (int32_t)( (((uint32_t)buffer[0]) << 12) |
        (((uint32_t)buffer[1]) << 4)  |
        (((uint32_t)buffer[2]) >> 4) );
		return BME_OK;
	}

	return BME_ERR_I2C;
}

static float get_celsius(bme_handle_t *sensor, int32_t raw_temperature){
	int32_t adc_T = raw_temperature;
	sensor->config.t_fine = 0;
	int32_t var1, var2, T;

	if (adc_T == 0x80000 || adc_T == -1) return 0.0f;

	// Oficjalny algorytm Bosch'a (arytmetyka stałoprzecinkowa 32-bitowa)
	var1 = ((((adc_T >> 3) - ((int32_t)sensor->config.dig_T1 << 1))) * ((int32_t)sensor->config.dig_T2)) >> 11;

	var2 = (((((adc_T >> 4) - ((int32_t)sensor->config.dig_T1)) *
			  ((adc_T >> 4) - ((int32_t)sensor->config.dig_T1))) >> 12) *
			((int32_t)sensor->config.dig_T3)) >> 14;

	sensor->config.t_fine = var1 + var2;

	T = (sensor->config.t_fine * 5 + 128) >> 8;

	return T;
}

static bme_status_t read_raw_hum(bme_handle_t *sensor, int32_t *raw_humidity){
	uint8_t buffer[2];
	if (sensor->read_reg(sensor->i2c_address, 0xFD , buffer, 2) == 0){
		*raw_humidity = (int32_t)(((uint32_t)buffer[0] << 8) | (uint32_t)buffer[1]);
		return BME_OK;
	}
	return BME_ERR_I2C;
}

static uint8_t get_humidity(bme_handle_t *sensor, int32_t adc_H){
	int32_t v_x1_u32r;

	v_x1_u32r = (sensor->config.t_fine - ((int32_t)76800));

	v_x1_u32r = (((((adc_H << 14) - (((int32_t)sensor->config.dig_H4) << 20) -
					(((int32_t)sensor->config.dig_H5) * v_x1_u32r)) + ((int32_t)16384)) >> 15) *
				 (((((((v_x1_u32r * ((int32_t)sensor->config.dig_H6)) >> 10) *
					  (((v_x1_u32r * ((int32_t)sensor->config.dig_H3)) >> 11) + ((int32_t)32768))) >> 10) +
					((int32_t)2097152)) * ((int32_t)sensor->config.dig_H2) + 8192) >> 14));

	v_x1_u32r = (v_x1_u32r - (((((v_x1_u32r >> 15) * (v_x1_u32r >> 15)) >> 7) * ((int32_t)sensor->config.dig_H1)) >> 4));

	v_x1_u32r = (v_x1_u32r < 0) ? 0 : v_x1_u32r;
	v_x1_u32r = (v_x1_u32r > 419430400) ? 419430400 : v_x1_u32r;

	return (uint8_t)(v_x1_u32r >> 22);
}

/* ---------------------------------------------------
 * ---------------PUBLIC FUNCTIONS -------------------
 * --------------------------------------------------- */

bme_status_t bme_Init(bme_handle_t *sensor){
	bme_status_t status;

//	IF 0x60(96) = original bme280
//	uint8_t chip_id = 0;
//	sensor->read_reg(sensor->i2c_address, 0xD0, &chip_id, 1);

	uint8_t config_data;

	// --- 1. SOFT RESET (Lekarstwo na zawieszony krzem) ---
	config_data = 0xB6; // Magiczna komenda resetu Boscha
	sensor->write_reg(sensor->i2c_address, 0xE0, &config_data, 1);
	sensor->delay_ms(50); // Musimy poczekać 50ms aż czujnik wstanie!

	status = read_cal_data(sensor);
	if (status != BME_OK) return status;

	status = sensor_wakeup(sensor);
	if (status != BME_OK) return status;

	sensor->is_initialized = 1;

	return BME_OK;
}

bme_status_t bme_ReadTemp(bme_handle_t *sensor){
	int32_t raw_temperature = 0;
	if (read_raw_temp(sensor, &raw_temperature) != BME_OK) return BME_ERR_MEAS;
	sensor->tempCx100 = get_celsius(sensor, raw_temperature);

	return BME_OK;
}

bme_status_t bme_ReadHum(bme_handle_t *sensor){
	int32_t raw_humidity = 0;
	if (read_raw_hum(sensor, &raw_humidity) != BME_OK) return BME_ERR_MEAS;
	sensor->air_hum = get_humidity(sensor, raw_humidity);
	return BME_OK;
}


/* Low-power optimization function */
bme_status_t bme_ForceMeasurement(bme_handle_t *sensor){
	uint8_t config_data = 0x21;

	if (sensor->write_reg(sensor->i2c_address, 0xF4, &config_data, 1) != 0) {
		return BME_ERR_I2C;
	}

	return BME_OK;
}

/*
 * ==============================	INIT	==============================
 */

bme_handle_t bme280 = {
	.i2c_address = 0x76,

	.read_reg = STM32_I2C_Read_Wrapper,
	.write_reg = STM32_I2C_Write_Wrapper,
	.delay_ms = STM32_Delay_Wrapper,

	.config = {
		.period = 10,
	},

	.tempCx100 = 0,
	.air_hum = 0,

	.is_initialized = 0
};








