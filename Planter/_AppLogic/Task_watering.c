#include "cmsis_os.h"
#include "../_AppLogic/AppLogic.h"
#include "main.h"
#include "../Screen/Lcd.h"
#include "../System/helpers.h"
#include "watering.h"

extern sensor_handle_t sensor;
extern sh1106_handle_t lcd_screen;

void StartWateringTask(void *argument){
    while(1){
        // Wait indefinitely for watering flag
        uint32_t flags = osThreadFlagsWait(FLAG_WATERING, osFlagsWaitAny, osWaitForever);
        
        if (flags != osFlagsErrorTimeout && (flags & osFlagsError) == 0) {
            
            // Wake up display if device is asleep
            if (!device_is_awake) {
                device_is_awake = 1;
                Sensors_PowerUp();
                SH1106_Wakeup(&lcd_screen);
                SH1106_Clear(&lcd_screen);
            }

            watering_active = 1;
            Watering_StartProcedure(&sensor, &lcd_screen);
            watering_active = 0;

            LCD_LoadHomeScreen(&lcd_screen);
            
            // Clear pending watering flags that might have accumulated
            osThreadFlagsClear(FLAG_WATERING);
        }
    }
}