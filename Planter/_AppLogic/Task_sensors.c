#include "cmsis_os.h"

#include "../Air_sensor/air_sens.h"
#include "../Light_sensor/light_sens.h"
#include "../Soil_sensor/soil_sens.h"
#include "../_AppLogic/AppLogic.h"
#include "../System/helpers.h"
#include "../System/plants.h"
#include "../BLE/ble_bthome.h"
#include "main.h"

extern ADC_HandleTypeDef hadc1;
extern sht_handle_t sht4x;
extern tsl_handle_t tsl25911;

void StartSensorsTask(void *argument){
    
    // Initial delay to let system stabilize
    osDelay(100);
    uint32_t last_10m_rtc = Get_RTC_Counter();
    uint32_t start_24h_rtc = last_10m_rtc;

    while(1){
        uint32_t current_rtc = Get_RTC_Counter();

        // 24-hour cycle check: archive completed day stats and reset accumulator
        if (current_rtc - start_24h_rtc >= 86400) {
            last_day_stats = current_stats;
            analysis_ready = 1;
            Plants_ResetStats(&current_stats);
            start_24h_rtc = current_rtc;
        }

        // 10-minute sample check
        if (current_rtc - last_10m_rtc >= 600) {
            // Read sensors if asleep (if awake, they were just read anyway)
            if (!device_is_awake) {
                AirSens_ReadValues();
                LightSens_ReadValues();
            }

            // Hysteresis for Day/Night determination (> 15 lx: Day, < 5 lx: Night)
            static uint8_t s_is_daytime = 1;
            if (tsl25911.lux > 15.0f) {
                s_is_daytime = 1;
            } else if (tsl25911.lux < 5.0f) {
                s_is_daytime = 0;
            }

            // Sanity check for SHT4x readings (reject I2C bus glitches / -40°C artifacts)
            if (sht4x.tempCx100 >= -2000 && sht4x.tempCx100 <= 7000 && sht4x.air_hum <= 100) {
                if (s_is_daytime) {
                    current_stats.temp_day_sum += sht4x.tempCx100;
                    current_stats.temp_day_count++;
                } else {
                    current_stats.temp_night_sum += sht4x.tempCx100;
                    current_stats.temp_night_count++;
                }

                current_stats.air_hum_sum += sht4x.air_hum;
                current_stats.air_hum_count++;
            }

            // Sanity check for TSL2591 readings (reject impossible lux spikes > 100k)
            if (tsl25911.lux <= 100000) {
                const PlantProfile_t *p = &plant_profiles[sensor.plant_index];
                if (tsl25911.lux > p->light_max_lx) {
                    current_stats.too_bright_count++;
                } else if (tsl25911.lux >= p->light_min_lx) {
                    current_stats.good_light_count++;
                } else {
                    current_stats.too_dark_count++;
                }
            }

            last_10m_rtc = current_rtc;
        }

        if (device_is_awake) {
            AirSens_ReadValues();
            LightSens_ReadValues();

            if (!watering_active) {
                SoilSens_Update(&sensor);
                if (sensor.hum_p <= sensor.watering_point) {
                    osThreadFlagsSet(WateringTaskHandle, FLAG_WATERING);
                }
            }

            // Normal mode refresh rate
            osDelay(2000);
        } else {
            // Read filtered soil moisture with 35ms power stabilization & 16-sample averaging
            SoilSens_Update(&sensor);

            // Send BTHome telemetry packet over UART DMA to nRF52805
            uint8_t batt_p = Battery_VoltageToPercent(Get_BatteryLevel());
            BLE_SendBTHomePacket(sht4x.tempCx100, sht4x.air_hum, sensor.hum_p, batt_p);
            BLE_WaitForTxComplete(10);
            
            // Check if soil is dry and needs watering
            if (sensor.hum_p <= sensor.watering_point) {
                // Wake up device and trigger watering task
                device_is_awake = 1;
                osThreadFlagsSet(WateringTaskHandle, FLAG_WATERING);
                // Give WateringTask time to take control; do not enter STOP mode
                osDelay(100);
            } else {
                // Soil is fine - go to sleep for 15 seconds
                System_Sleep(15);
            }
        }
    }
}