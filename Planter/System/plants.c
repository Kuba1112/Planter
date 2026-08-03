#include "plants.h"
#include <string.h>
#include <stdio.h>

PlantStats_t current_stats = {0};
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

void Plants_ResetStats(void) {
    current_stats.temp_day_sum = 0;
    current_stats.temp_night_sum = 0;
    current_stats.air_hum_sum = 0;
    current_stats.temp_day_count = 0;
    current_stats.temp_night_count = 0;
    current_stats.air_hum_count = 0;
    current_stats.good_light_count = 0;
}

void Plants_Evaluate(uint8_t plant_idx, char* light_res, char* temp_res, char* hum_res) {
    if (plant_idx >= NUM_PLANT_PROFILES) plant_idx = 0;
    const PlantProfile_t *p = &plant_profiles[plant_idx];

    // Evaluate Light
    // good_light_count is number of 10 minute intervals
    // light_hours * 6 = required intervals
    if (current_stats.good_light_count >= (p->light_hours * 6)) {
        strcpy(light_res, "All good!");
    } else {
        strcpy(light_res, "Not enough!");
    }

    // Evaluate Temp
    uint8_t temp_ok = 1;
    if (current_stats.temp_day_count > 0) {
        int32_t avg_day_x100 = current_stats.temp_day_sum / current_stats.temp_day_count;
        if (avg_day_x100 < p->temp_day_min_x100) { strcpy(temp_res, "Too cold(D)"); temp_ok = 0; }
        else if (avg_day_x100 > p->temp_day_max_x100) { strcpy(temp_res, "Too hot(D)"); temp_ok = 0; }
    }
    if (temp_ok && current_stats.temp_night_count > 0) {
        int32_t avg_night_x100 = current_stats.temp_night_sum / current_stats.temp_night_count;
        if (avg_night_x100 < p->temp_night_min_x100) { strcpy(temp_res, "Too cold(N)"); temp_ok = 0; }
        else if (avg_night_x100 > p->temp_night_max_x100) { strcpy(temp_res, "Too hot(N)"); temp_ok = 0; }
    }
    if (temp_ok) {
        strcpy(temp_res, "All good!");
    }

    // Evaluate Humidity
    if (current_stats.air_hum_count > 0) {
        int32_t avg_hum = current_stats.air_hum_sum / current_stats.air_hum_count / 100;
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
