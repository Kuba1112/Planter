/**
 * @file    helpers.h
 * @brief   Set of useful hardware specific functions used jn other modules
 * @details Debug functions, gpio, memory, peripherals
 *
 *
 */
#ifndef INC_HELPERS_H_
#define INC_HELPERS_H_

// ---------------------------------------------- includes ----------------------------------------
#include "main.h"
#include <stdint.h>
#include "watering.h"
#include "AppLogic.h"
#include "sht4x.h"

// ---------------------------------------------- defines -----------------------------------------
//	FLASH variables addresses

#define FLASH_STORAGE_PAGE_ADDR 0x0800FC00 						//	Address of last flash page

#define FLASH_ADDR_CALIB_MIN  (FLASH_STORAGE_PAGE_ADDR + 0x00)	//	Variables data offsets (2 bytes each)
#define FLASH_ADDR_CALIB_MAX  (FLASH_STORAGE_PAGE_ADDR + 0x02)
#define FLASH_ADDR_WTR_PT     (FLASH_STORAGE_PAGE_ADDR + 0x04)
#define FLASH_ADDR_WTR_T      (FLASH_STORAGE_PAGE_ADDR + 0x06)
#define FLASH_ADDR_PLANT_IDX  (FLASH_STORAGE_PAGE_ADDR + 0x08)
#define FLASH_ADDR_LAST_WTR   (FLASH_STORAGE_PAGE_ADDR + 0x0C)  //  4 Bytes variable (4-byte aligned)
#define FLASH_ADDR_BLE_COUNTER (FLASH_STORAGE_PAGE_ADDR + 0x10) //  4 Bytes variable (4-byte aligned)

// ---------------------------------------------- functions ---------------------------------------
void ScanI2C(void);

uint8_t is_button_clicked(GPIO_TypeDef* GPIOx, uint16_t GPIO_Pin);

//	Save  &	Load to flash Functions
void Save_To_Flash(sensor_handle_t *sensor);
void Load_From_Flash(sensor_handle_t *sensor);

//	DEEP SLEEP FUNCTIONS
void Set_RTC_Alarm_Seconds(uint32_t seconds_to_sleep);
void System_Sleep(uint32_t seconds_to_sleep);
uint32_t Get_RTC_Counter(void);

void Save_RTC_Timestamp(sensor_handle_t *sensor);
uint32_t Get_Last_Watering(sensor_handle_t *sensor);

uint16_t Get_BatteryLevel(void);
uint8_t Battery_VoltageToPercent(uint16_t voltage_centi);
int16_t Get_LastWateringTime(void);

void Sensors_PowerUp(void);
void Sensors_PowerDown(void);

uint8_t AppLogic_DetailsScreen(sensor_handle_t *sens, sh1106_handle_t *lcd);
uint8_t AppLogic_DataScreen(sensor_handle_t *sens, sht_handle_t *air, sh1106_handle_t *lcd);


#endif /* INC_HELPERS_H_ */
