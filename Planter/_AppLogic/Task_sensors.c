#include "cmsis_os.h"

#include "../Air_sensor/air_sens.h"
#include "../Light_sensor/light_sens.h"
#include "../Soil_sensor/soil_sens.h"
#include "../_AppLogic/AppLogic.h"
#include "../System/helpers.h"
#include "../System/plants.h"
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

        // 24-hour cycle check
        if (current_rtc - start_24h_rtc >= 86400) {
            analysis_ready = 1;
            Plants_ResetStats();
            start_24h_rtc = current_rtc;
        }

        // 10-minute sample check
        if (current_rtc - last_10m_rtc >= 600) {
            // Read sensors if asleep (if awake, they were just read anyway)
            if (!device_is_awake) {
                AirSens_ReadValues();
                LightSens_ReadValues();
            }

            // Record to stats
            if (tsl25911.lux > 10.0f) {
                // Day
                current_stats.temp_day_sum += sht4x.tempCx100;
                current_stats.temp_day_count++;
            } else {
                // Night
                current_stats.temp_night_sum += sht4x.tempCx100;
                current_stats.temp_night_count++;
            }

            current_stats.air_hum_sum += sht4x.air_hum;
            current_stats.air_hum_count++;

            const PlantProfile_t *p = &plant_profiles[sensor.plant_index];
            if (tsl25911.lux >= p->light_min_lx && tsl25911.lux <= p->light_max_lx) {
                current_stats.good_light_count++;
            }

            last_10m_rtc = current_rtc;
        }

        if (device_is_awake) {
            AirSens_ReadValues();
            LightSens_ReadValues();

            if (!watering_active) {
                // Trigger ADC conversion and get value
                Sensors_PowerUp();
                HAL_ADC_Start(&hadc1);
                if (HAL_ADC_PollForConversion(&hadc1, 100) == HAL_OK) {
                    uint32_t adc_raw_value = HAL_ADC_GetValue(&hadc1);
                    hum_get_p(&sensor, adc_raw_value);
                    // Analog watchdog interrupt handles the watering trigger automatically
                }
                Sensors_PowerDown();
            }

            // Normal mode refresh rate
            osDelay(2000);
        } else {
            // Wake up sensor for measurement
            Sensors_PowerUp();
            
            // Trigger ADC conversion to check soil moisture while asleep
            HAL_ADC_Start(&hadc1);
            if (HAL_ADC_PollForConversion(&hadc1, 100) == HAL_OK) {
                uint32_t adc_raw_value = HAL_ADC_GetValue(&hadc1);
                hum_get_p(&sensor, adc_raw_value);
            }
            
            // Power off sensor
            Sensors_PowerDown();
            
            // Sleep mode refresh rate (15 seconds) - This long delay triggers tickless idle
            osDelay(15000);
        }
    }
}