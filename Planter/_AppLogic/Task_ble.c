#include "cmsis_os.h"
#include "../_AppLogic/AppLogic.h"
#include "../Air_sensor/air_sens.h"
#include "../Soil_sensor/soil_sens.h"
#include "../System/helpers.h"
#include "../BLE/ble_bthome.h"
#include "main.h"

extern sensor_handle_t sensor;
extern sht_handle_t sht4x;

void StartBLETask(void *argument){
    // Initial delay to let peripherals and BLE module boot
    osDelay(500);

    while(1){
        // Broadcast every 15 s (or on FLAG_BLE_SEND) while the device is awake.
        // The FreeRTOS tick is frozen during STOP mode, so this timeout only runs
        // down while the MCU is awake. While asleep, SensorsTask sends the telemetry
        // itself in its 15 s wake window, so we must not send then as well:
        // two senders would share the UART/DMA buffer.
        // (Previously the asleep branch waited forever for FLAG_BLE_SEND, which is
        // never set, so after the first sleep this task never sent again.)
        osThreadFlagsWait(FLAG_BLE_SEND, osFlagsWaitAny, 15000);

        if (device_is_awake && !watering_active) {
            uint8_t batt_p = Battery_VoltageToPercent(Get_BatteryLevel());
            BLE_SendBTHomePacket(sht4x.tempCx100, sht4x.air_hum, sensor.hum_p, batt_p);
        }
    }
}
