#include "plants.h"
#include <string.h>
#include <stdio.h>

PlantStats_t current_stats = {0};
PlantStats_t last_day_stats = {0};
uint8_t analysis_ready = 0;

const PlantProfile_t plant_profiles[NUM_PLANT_PROFILES] = {
    {
        .name = "Poinsettia",
        .light_min_lx = 3000,
        .light_max_lx = 8000,
        .light_hours = 12,
        .temp_day_min_x100 = 2000,
        .temp_day_max_x100 = 2400,
        .temp_night_min_x100 = 1600,
        .temp_night_max_x100 = 1800,
        .hum_min = 50,
        .hum_max = 70
    },
    {
        .name = "Monstera",
        .light_min_lx = 1000,
        .light_max_lx = 4000,
        .light_hours = 10,
        .temp_day_min_x100 = 2000,
        .temp_day_max_x100 = 3000,
        .temp_night_min_x100 = 1800,
        .temp_night_max_x100 = 2200,
        .hum_min = 60,
        .hum_max = 80
    },
    {
        .name = "Succulent",
        .light_min_lx = 5000,
        .light_max_lx = 20000,
        .light_hours = 14,
        .temp_day_min_x100 = 2000,
        .temp_day_max_x100 = 3500,
        .temp_night_min_x100 = 1000,
        .temp_night_max_x100 = 2000,
        .hum_min = 30,
        .hum_max = 50
    }
};

void Plants_ResetStats(PlantStats_t *stats) {
    if (stats == NULL) return;
    memset(stats, 0, sizeof(PlantStats_t));
}

void Plants_Evaluate(uint8_t plant_idx, const PlantStats_t *stats, char* light_res, char* temp_res, char* hum_res) {
    if (plant_idx >= NUM_PLANT_PROFILES) plant_idx = 0;
    if (stats == NULL) stats = &last_day_stats;
    const PlantProfile_t *p = &plant_profiles[plant_idx];

    // 1. Evaluate Light
    // If plant spent more than 2 hours in excessive brightness (12 samples of 10 min)
    if (stats->too_bright_count >= 12) {
        strcpy(light_res, "Too bright!");
    } else if (stats->good_light_count >= (p->light_hours * 6)) {
        strcpy(light_res, "All good!");
    } else {
        strcpy(light_res, "Too dark!");
    }

    // 2. Evaluate Temperature (Day & Night)
    uint8_t temp_ok = 1;
    if (stats->temp_day_count > 0) {
        int32_t avg_day_x100 = (int32_t)(stats->temp_day_sum / stats->temp_day_count);
        if (avg_day_x100 < p->temp_day_min_x100) { 
            strcpy(temp_res, "Too cold(D)"); 
            temp_ok = 0; 
        } else if (avg_day_x100 > p->temp_day_max_x100) { 
            strcpy(temp_res, "Too hot(D)"); 
            temp_ok = 0; 
        }
    }
    if (temp_ok && stats->temp_night_count > 0) {
        int32_t avg_night_x100 = (int32_t)(stats->temp_night_sum / stats->temp_night_count);
        if (avg_night_x100 < p->temp_night_min_x100) { 
            strcpy(temp_res, "Too cold(N)"); 
            temp_ok = 0; 
        } else if (avg_night_x100 > p->temp_night_max_x100) { 
            strcpy(temp_res, "Too hot(N)"); 
            temp_ok = 0; 
        }
    }
    if (temp_ok) {
        if (stats->temp_day_count == 0 && stats->temp_night_count == 0) {
            strcpy(temp_res, "No data");
        } else {
            strcpy(temp_res, "All good!");
        }
    }

    // 3. Evaluate Air Humidity (Fix: SHT4x air_hum is 0-100%, NO division by 100!)
    if (stats->air_hum_count > 0) {
        int32_t avg_hum = (int32_t)(stats->air_hum_sum / stats->air_hum_count);
        if (avg_hum < p->hum_min) {
            strcpy(hum_res, "Too dry!");
        } else if (avg_hum > p->hum_max) {
            strcpy(hum_res, "Too wet!");
        } else {
            strcpy(hum_res, "All good!");
        }
    } else {
        strcpy(hum_res, "No data");
    }
}
