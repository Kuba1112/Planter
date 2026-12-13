/**
 * @file system_coordinator.hpp
 * @brief Thread-safe and ISR-safe device operating mode coordinator (State Machine / Mediator)
 *        with ISR button debounce and post-wakeup bounce guard.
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
    static constexpr uint32_t kIrqDebounceMs = 80u;
    static constexpr uint32_t kWakeupGuardMs = 250u;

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

    /**
     * @brief Filter an EXTI button interrupt with debounce and post-wakeup bounce suppression.
     *
     * Always wakes immediately from Sleeping (even though tick count was suspended in STOP),
     * then suppresses menu-opening events for @ref kWakeupGuardMs to prevent switch bounce
     * on the waking press from accidentally opening a submenu.
     *
     * @param now_ms          Current monotonic millisecond tick (e.g. HAL_GetTick()).
     * @param woke_from_sleep Set to true if this edge transitioned Sleeping -> Awake.
     * @return true if the button event should be acted upon, false if rejected as bounce.
     */
    bool acceptButtonIrq(uint32_t now_ms, bool& woke_from_sleep) {
        rtos::CriticalSection cs;
        if (mode_ == DeviceMode::Sleeping) {
            mode_ = DeviceMode::Awake;
            last_wakeup_ms_ = now_ms;
            has_wakeup_guard_ = true;
            last_button_irq_ms_ = now_ms;
            has_button_irq_ = true;
            woke_from_sleep = true;
            return true;
        }

        woke_from_sleep = false;

        if (has_wakeup_guard_) {
            if ((now_ms - last_wakeup_ms_) < kWakeupGuardMs) {
                return false;
            }
            has_wakeup_guard_ = false;
        }

        if (has_button_irq_ && ((now_ms - last_button_irq_ms_) < kIrqDebounceMs)) {
            return false;
        }

        last_button_irq_ms_ = now_ms;
        has_button_irq_ = true;
        return true;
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
    uint32_t last_button_irq_ms_{0u};
    uint32_t last_wakeup_ms_{0u};
    bool has_button_irq_{false};
    bool has_wakeup_guard_{false};
};

} // namespace app

#endif /* PLANTER_APP_SYSTEM_COORDINATOR_HPP_ */
