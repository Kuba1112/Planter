/**
 * @file plant_stats.hpp
 * @brief 24-hour environmental statistics accumulator and plant condition evaluator.
 */

#ifndef PLANTER_DOMAIN_PLANT_STATS_HPP_
#define PLANTER_DOMAIN_PLANT_STATS_HPP_

#include <cstdint>
#include "mutex.hpp"
#include "plant_profile.hpp"

namespace domain {

/** @brief Accumulated 10-minute environmental samples over a 24-hour window. */
struct PlantStats {
    int64_t temp_day_sum{0};
    int64_t temp_night_sum{0};
    uint32_t air_hum_sum{0u};
    uint16_t temp_day_count{0u};
    uint16_t temp_night_count{0u};
    uint16_t air_hum_count{0u};
    uint16_t good_light_count{0u};
    uint16_t too_bright_count{0u};
    uint16_t too_dark_count{0u};
};

/** @brief Human-readable 24-hour evaluation results for the Data screen. */
struct PlantEvaluation {
    bool ready{false};
    const char* light_status{"No data"};
    const char* temp_status{"No data"};
    const char* hum_status{"No data"};
};

/**
 * @brief Thread-safe tracker for 10-minute samples, day/night hysteresis, and 24h rollover.
 */
class PlantStatsTracker {
public:
    explicit PlantStatsTracker(rtos::Mutex& mutex);

    /** @brief Record one 10-minute sample with sanity filtering and day/night hysteresis. */
    void recordSample(uint8_t plant_index, int32_t temp_c_x100, uint8_t air_hum_pct, uint32_t lux);

    /** @brief Archive current 24h stats as the completed day and reset accumulators. */
    void finishDayCycle();

    /** @brief Evaluate the last completed 24-hour window against the given plant profile. */
    PlantEvaluation evaluateLastDay(uint8_t plant_index) const;

private:
    rtos::Mutex& mutex_;
    PlantStats current_{};
    PlantStats last_day_{};
    bool analysis_ready_{false};
    bool is_daytime_{true};
};

} // namespace domain

#endif /* PLANTER_DOMAIN_PLANT_STATS_HPP_ */
