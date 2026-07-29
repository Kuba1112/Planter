#ifndef SHT4X_H_
#define SHT4X_H_

#include <stdint.h>

//		SENSOR MAIN HANDLE
typedef struct{
	uint8_t i2c_address;			// sensors' I2C address

	int32_t tempCx100;				// temperature saved in integer type (real temp is devided by 100)
	uint8_t air_hum;				// relative air humidity (0-100)

	uint8_t is_initialized;			// is sensor set up flag
} sht_handle_t;

//		STATE DEFINITION
typedef enum {
	SHT_OK       	= 0x00,
	SHT_ERR_I2C  	= 0x01,
	SHT_ERR_MEAS    = 0x02,
	SHT_ERR_INIT 	= 0x03,
	SHT_BUSY		= 0x04,
	SHT_ERR_CRC     = 0x05
} sht_status_t;

// ---------------------------------------------- functions ---------------------------------------
/* Sensor API */
sht_status_t sht_Init(sht_handle_t *sensor);
sht_status_t sht_ForceMeasurement(sht_handle_t *sensor);
sht_status_t sht_ReadData(sht_handle_t *sensor);

#endif /* SHT4X_H_ */
