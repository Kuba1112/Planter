/**
 * @file system_coordinator.hpp
 * @brief Thread-safe and ISR-safe device operating mode coordinator (State Machine / Mediator).
 */

#ifndef PLANTER_APP_SYSTEM_COORDINATOR_HPP_
#define PLANTER_APP_SYSTEM_COORDINATOR_HPP_

#include <cstdint>
#include "mutex.hpp"

namespace app {

/** @brief High-level operating mode of the PlantCare device. */
enum class DeviceMode : uint8_t {
    Awake = 0,
    Watering,
    Sleeping
};

/**
 * @brief Coordinates transitions between Awake, Watering, and Sleeping modes safely across tasks and ISRs.
 */
class SystemCoordinator {
public:
    /** @return Current device operating mode. */
    DeviceMode mode() const {
        rtos::CriticalSection cs;
        return mode_;
    }

    /** @return true if device is in Awake or Watering mode. */
    bool isAwake() const {
        return mode() != DeviceMode::Sleeping;
    }

    /** @return true if an automatic watering procedure is currently running. */
    bool isWatering() const {
        return mode() == DeviceMode::Watering;
    }

    /** @return true if device is in Sleeping mode. */
    bool isSleeping() const {
        return mode() == DeviceMode::Sleeping;
    }

    /**
     * @brief Transition from Sleeping to Awake (ISR-safe).
     * @return true if the device was previously sleeping and has now woken up.
     */
    bool wakeFromSleep() {
        rtos::CriticalSection cs;
        if (mode_ == DeviceMode::Sleeping) {
            mode_ = DeviceMode::Awake;
            return true;
        }
        return false;
    }

    /** @brief Transition from Awake to Sleeping (ignored if watering is active). */
    bool enterSleep() {
        rtos::CriticalSection cs;
        if (mode_ == DeviceMode::Awake) {
            mode_ = DeviceMode::Sleeping;
            return true;
        }
        return false;
    }

    /** @brief Enter Watering mode (from either Awake or Sleeping). */
    void beginWatering() {
        rtos::CriticalSection cs;
        mode_ = DeviceMode::Watering;
    }

    /** @brief Leave Watering mode and return to Awake mode. */
    void endWatering() {
        rtos::CriticalSection cs;
        mode_ = DeviceMode::Awake;
    }

private:
    volatile DeviceMode mode_{DeviceMode::Awake};
};

} // namespace app

#endif /* PLANTER_APP_SYSTEM_COORDINATOR_HPP_ */
