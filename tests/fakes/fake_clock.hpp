#ifndef PLANTER_TESTS_FAKE_CLOCK_HPP_
#define PLANTER_TESTS_FAKE_CLOCK_HPP_

#include <cstdint>
#include <vector>

#include "ports/i_system_clock.hpp"

namespace test_fakes {

/**
 * @brief Deterministic virtual clock where delayMs() immediately advances nowMs().
 */
class FakeClock final : public domain::ports::ISystemClock {
public:
    explicit FakeClock(uint32_t initial_ms = 0u) : now_ms_(initial_ms) {}

    uint32_t nowMs() const override { return now_ms_; }

    void delayMs(uint32_t ms) override {
        now_ms_ += ms;
        total_delay_ms_ += ms;
        delay_history_.push_back(ms);
    }

    void advanceMs(uint32_t ms) { now_ms_ += ms; }
    void setNowMs(uint32_t ms) { now_ms_ = ms; }

    uint32_t totalDelayMs() const { return total_delay_ms_; }
    const std::vector<uint32_t>& delayHistory() const { return delay_history_; }

private:
    uint32_t now_ms_{0u};
    uint32_t total_delay_ms_{0u};
    std::vector<uint32_t> delay_history_{};
};

} // namespace test_fakes

#endif /* PLANTER_TESTS_FAKE_CLOCK_HPP_ */
