/**
 * @file plant_profile.hpp
 * @brief Flash-resident plant care profiles (light, day/night temperature, humidity ranges).
 */

#ifndef PLANTER_DOMAIN_PLANT_PROFILE_HPP_
#define PLANTER_DOMAIN_PLANT_PROFILE_HPP_

#include <array>
#include <cstddef>
#include <cstdint>

namespace domain {

/** @brief Optimal environmental ranges for a supported plant species. */
struct PlantProfile {
    const char* name;
    uint32_t light_min_lx;
    uint32_t light_max_lx;
    uint8_t light_hours;
    int16_t temp_day_min_x100;
    int16_t temp_day_max_x100;
    int16_t temp_night_min_x100;
    int16_t temp_night_max_x100;
    uint8_t hum_min;
    uint8_t hum_max;
};

constexpr size_t kNumPlantProfiles = 3u;

/** @brief Constant table of built-in plant profiles stored in Flash (.rodata). */
constexpr std::array<PlantProfile, kNumPlantProfiles> kPlantProfiles = {{
    {"Poinsettia", 3000u,  8000u, 12u, 2000, 2400, 1600, 1800, 50u, 70u},
    {"Monstera",   1000u,  4000u, 10u, 2000, 3000, 1800, 2200, 60u, 80u},
    {"Succulent",  5000u, 20000u, 14u, 2000, 3500, 1000, 2000, 30u, 50u}
}};

/** @return Validated plant profile reference (falls back to index 0 if out of bounds). */
constexpr const PlantProfile& plantProfileAt(uint8_t index) {
    return (index < kNumPlantProfiles) ? kPlantProfiles[index] : kPlantProfiles[0];
}

} // namespace domain

#endif /* PLANTER_DOMAIN_PLANT_PROFILE_HPP_ */
