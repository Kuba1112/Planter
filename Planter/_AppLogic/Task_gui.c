#include "cmsis_os.h"
#include "../Screen/Lcd.h"
#include "../_AppLogic/AppLogic.h"
#include "main.h"
#include "../System/helpers.h"
#include "../Air_sensor/air_sens.h"
#include "../System/settings.h"

extern sh1106_handle_t lcd_screen;
extern sensor_handle_t sensor;
extern sht_handle_t sht4x;

void StartGUITask(void *argument){
    
    // Initial delay to let system start
    osDelay(100);
    uint32_t last_activity_time = HAL_GetTick();

    while(1){
        if (device_is_awake) {
            // Check for button press with 0 timeout (polling style since we need to refresh LCD)
            // Or wait up to 500ms
            uint32_t flags = osThreadFlagsWait(FLAG_BTN_WAKEUP | FLAG_BTN_SETTINGS | FLAG_BTN_DETAILS | FLAG_BTN_DATA, osFlagsWaitAny, 500);
            
            if (flags != osFlagsErrorTimeout && (flags & osFlagsError) == 0) {
                if (!watering_active) {
                    if (flags & FLAG_BTN_SETTINGS) {
                        Sensors_PowerDown();
                        settings_menu(&sensor, &lcd_screen);
                        Sensors_PowerUp();
                        LCD_LoadHomeScreen(&lcd_screen);
                        
                        // Clear pending flags that might have accumulated during menu
                        osThreadFlagsClear(FLAG_BTN_WAKEUP | FLAG_BTN_SETTINGS | FLAG_BTN_DETAILS | FLAG_BTN_DATA);
                        last_activity_time = HAL_GetTick();
                    }
                    else if (flags & FLAG_BTN_DETAILS) {
                        AppLogic_DetailsScreen(&sensor, &lcd_screen);
                        LCD_LoadHomeScreen(&lcd_screen);
                        last_activity_time = HAL_GetTick();
                        osThreadFlagsClear(FLAG_BTN_WAKEUP | FLAG_BTN_SETTINGS | FLAG_BTN_DETAILS | FLAG_BTN_DATA);
                    }
                    else if (flags & FLAG_BTN_DATA) {
                        AppLogic_DataScreen(&sensor, &sht4x, &lcd_screen);
                        LCD_LoadHomeScreen(&lcd_screen);
                        last_activity_time = HAL_GetTick();
                        osThreadFlagsClear(FLAG_BTN_WAKEUP | FLAG_BTN_SETTINGS | FLAG_BTN_DETAILS | FLAG_BTN_DATA);
                    }
                } else {
                    // Ignore button presses during watering
                    osThreadFlagsClear(FLAG_BTN_WAKEUP | FLAG_BTN_SETTINGS | FLAG_BTN_DETAILS | FLAG_BTN_DATA);
                }
            }
            
            // Refresh Home Screen (if not in menus and not watering)
            if (!watering_active) {
                LCD_PrintTemp(&lcd_screen, sht4x.tempCx100, 2, 2);
                LCD_PrintAirHum(&lcd_screen, sht4x.air_hum, 3, 2);
                LCD_PrintHum(&lcd_screen, sensor.hum_p, 6, 2);
            } else {
                // Keep activity timer fresh while watering
                last_activity_time = HAL_GetTick();
            }

            // Check for inactivity (only go to sleep if watering is not active)
            if (!watering_active && (HAL_GetTick() - last_activity_time) > (INACTIVITY_TIME * 1000)) { 
                device_is_awake = 0;
                SH1106_Sleep(&lcd_screen);
                Sensors_PowerDown();
            }
        } else {
            // Asleep, wait indefinitely for Wakeup flag
            uint32_t flags = osThreadFlagsWait(FLAG_BTN_WAKEUP, osFlagsWaitAny, osWaitForever);
            if (flags != osFlagsErrorTimeout && (flags & osFlagsError) == 0) {
                device_is_awake = 1;
                Sensors_PowerUp();
                SH1106_Wakeup(&lcd_screen);
                LCD_LoadHomeScreen(&lcd_screen);
                last_activity_time = HAL_GetTick();
                
                osThreadFlagsClear(FLAG_BTN_WAKEUP | FLAG_BTN_SETTINGS | FLAG_BTN_DETAILS | FLAG_BTN_DATA);
                osDelay(200); // debounce
            }
        }
    }
}