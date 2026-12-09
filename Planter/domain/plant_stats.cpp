/**
 * @file plant_stats.cpp
 * @brief Implementation of @ref domain::PlantStatsTracker.
 */

#include "plant_stats.hpp"

namespace domain {

namespace {
constexpr uint32_t kDayThresholdLx = 15u;
constexpr uint32_t kNightThresholdLx = 5u;
constexpr int32_t kMinValidTempX100 = -2000;
constexpr int32_t kMaxValidTempX100 = 7000;
constexpr uint32_t kMaxValidLux = 100000u;
constexpr uint16_t kExcessiveBrightSamples = 12u; /* 2 hours at 10-min intervals */
} // namespace

PlantStatsTracker::PlantStatsTracker(rtos::Mutex& mutex) : mutex_(mutex) {}

void PlantStatsTracker::recordSample(uint8_t plant_index,
                                     int32_t temp_c_x100,
                                     uint8_t air_hum_pct,
                                     uint32_t lux) {
    rtos::LockGuard lock(mutex_);

    if (lux > kDayThresholdLx) {
        is_daytime_ = true;
    } else if (lux < kNightThresholdLx) {
        is_daytime_ = false;
    }

    if ((temp_c_x100 >= kMinValidTempX100) && (temp_c_x100 <= kMaxValidTempX100) &&
        (air_hum_pct <= 100u)) {
        if (is_daytime_) {
            current_.temp_day_sum += temp_c_x100;
            current_.temp_day_count++;
        } else {
            current_.temp_night_sum += temp_c_x100;
            current_.temp_night_count++;
        }
        current_.air_hum_sum += air_hum_pct;
        current_.air_hum_count++;
    }

    if (lux <= kMaxValidLux) {
        const PlantProfile& profile = plantProfileAt(plant_index);
        if (lux > profile.light_max_lx) {
            current_.too_bright_count++;
        } else if (lux >= profile.light_min_lx) {
            current_.good_light_count++;
        } else {
            current_.too_dark_count++;
        }
    }
}

void PlantStatsTracker::finishDayCycle() {
    rtos::LockGuard lock(mutex_);
    last_day_ = current_;
    current_ = PlantStats{};
    analysis_ready_ = true;
}

PlantEvaluation PlantStatsTracker::evaluateLastDay(uint8_t plant_index) const {
    PlantStats stats{};
    bool ready = false;
    {
        rtos::LockGuard lock(mutex_);
        stats = last_day_;
        ready = analysis_ready_;
    }

    PlantEvaluation eval{};
    eval.ready = ready;
    if (!ready) {
        return eval;
    }

    const PlantProfile& p = plantProfileAt(plant_index);

    /* 1. Light evaluation */
    if (stats.too_bright_count >= kExcessiveBrightSamples) {
        eval.light_status = "Too bright!";
    } else if (stats.good_light_count >= static_cast<uint16_t>(p.light_hours * 6u)) {
        eval.light_status = "All good!";
    } else {
        eval.light_status = "Too dark!";
    }

    /* 2. Temperature evaluation (Day & Night) */
    bool temp_ok = true;
    if (stats.temp_day_count > 0u) {
        const int32_t avg_day = static_cast<int32_t>(stats.temp_day_sum / stats.temp_day_count);
        if (avg_day < p.temp_day_min_x100) {
            eval.temp_status = "Too cold(D)";
            temp_ok = false;
        } else if (avg_day > p.temp_day_max_x100) {
            eval.temp_status = "Too hot(D)";
            temp_ok = false;
        }
    }
    if (temp_ok && (stats.temp_night_count > 0u)) {
        const int32_t avg_night = static_cast<int32_t>(stats.temp_night_sum / stats.temp_night_count);
        if (avg_night < p.temp_night_min_x100) {
            eval.temp_status = "Too cold(N)";
            temp_ok = false;
        } else if (avg_night > p.temp_night_max_x100) {
            eval.temp_status = "Too hot(N)";
            temp_ok = false;
        }
    }
    if (temp_ok) {
        eval.temp_status = ((stats.temp_day_count == 0u) && (stats.temp_night_count == 0u))
                               ? "No data"
                               : "All good!";
    }

    /* 3. Air humidity evaluation */
    if (stats.air_hum_count > 0u) {
        const uint32_t avg_hum = stats.air_hum_sum / stats.air_hum_count;
        if (avg_hum < p.hum_min) {
            eval.hum_status = "Too dry!";
        } else if (avg_hum > p.hum_max) {
            eval.hum_status = "Too wet!";
        } else {
            eval.hum_status = "All good!";
        }
    } else {
        eval.hum_status = "No data";
    }

    return eval;
}

} // namespace domain
