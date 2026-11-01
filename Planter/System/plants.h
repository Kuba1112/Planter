#ifndef PLANTS_H_
#define PLANTS_H_

#include <stdint.h>

typedef struct {
    const char *name;
    uint32_t light_min_lx;
    uint32_t light_max_lx;
    uint8_t light_hours;
    int16_t temp_day_min_x100;
    int16_t temp_day_max_x100;
    int16_t temp_night_min_x100;
    int16_t temp_night_max_x100;
    uint8_t hum_min;
    uint8_t hum_max;
} PlantProfile_t;

typedef struct {
    uint32_t temp_day_sum;
    uint32_t temp_night_sum;
    uint32_t air_hum_sum;
    uint16_t temp_day_count;
    uint16_t temp_night_count;
    uint16_t air_hum_count;
    uint16_t good_light_count;
    uint16_t too_bright_count;
    uint16_t too_dark_count;
} PlantStats_t;

#define NUM_PLANT_PROFILES 3

extern const PlantProfile_t plant_profiles[NUM_PLANT_PROFILES];
extern PlantStats_t current_stats;
extern PlantStats_t last_day_stats;
extern uint8_t analysis_ready;

void Plants_ResetStats(PlantStats_t *stats);
void Plants_Evaluate(uint8_t plant_idx, const PlantStats_t *stats, char* light_res, char* temp_res, char* hum_res);

#endif /* PLANTS_H_ */
