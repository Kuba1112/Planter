#include <gtest/gtest.h>
#include <gmock/gmock.h>

#include "fakes/fake_clock.hpp"
#include "mocks/bsp_mocks.hpp"
#include "mutex.hpp"
#include "task_watchdog.hpp"

namespace {

using domain::WatchdogTask;

class TaskWatchdogTest : public ::testing::Test {
protected:
    void SetUp() override {
        ASSERT_TRUE(mutex_.init());
    }

    ::testing::StrictMock<test_mocks::MockWatchdog> hw_wdg_{};
    test_fakes::FakeClock clock_{1000u};
    rtos::Mutex mutex_{};
    domain::TaskWatchdog wdg_{hw_wdg_, clock_, mutex_};
};

TEST_F(TaskWatchdogTest, KicksHardwareWatchdogWhenAllRequiredTasksCheckIn) {
    wdg_.setTaskRequired(WatchdogTask::Sensors, true);
    wdg_.setTaskRequired(WatchdogTask::Gui, true);
    wdg_.setTaskRequired(WatchdogTask::Ble, true);

    clock_.advanceMs(5000u);
    wdg_.checkin(WatchdogTask::Sensors);
    wdg_.checkin(WatchdogTask::Gui);
    wdg_.checkin(WatchdogTask::Ble);

    EXPECT_CALL(hw_wdg_, kick()).Times(1);
    EXPECT_TRUE(wdg_.evaluateAndKick());
    EXPECT_EQ(wdg_.stalledMask(), 0u);
}

TEST_F(TaskWatchdogTest, RefusesToKickWhenAnyRequiredTaskStalls) {
    wdg_.setTaskRequired(WatchdogTask::Sensors, true);
    wdg_.setTaskRequired(WatchdogTask::Gui, true);

    // Sensors checks in, but Gui stalls past 15 s timeout
    clock_.advanceMs(8000u);
    wdg_.checkin(WatchdogTask::Sensors);
    clock_.advanceMs(8000u); // now 16 s since Gui enabled
    wdg_.checkin(WatchdogTask::Sensors);

    EXPECT_CALL(hw_wdg_, kick()).Times(0);
    EXPECT_FALSE(wdg_.evaluateAndKick());
    EXPECT_EQ(wdg_.stalledMask(), static_cast<uint8_t>(1u << static_cast<uint8_t>(WatchdogTask::Gui)));
}

TEST_F(TaskWatchdogTest, UnrequiredTasksDuringSleepDoNotBlockWatchdogKick) {
    wdg_.setTaskRequired(WatchdogTask::Sensors, true);
    wdg_.setTaskRequired(WatchdogTask::Gui, false);
    wdg_.setTaskRequired(WatchdogTask::Ble, false);

    clock_.advanceMs(60000u);
    wdg_.checkin(WatchdogTask::Sensors);

    EXPECT_CALL(hw_wdg_, kick()).Times(1);
    EXPECT_TRUE(wdg_.evaluateAndKick());
    EXPECT_EQ(wdg_.stalledMask(), 0u);
}

TEST_F(TaskWatchdogTest, EnablingWateringTaskResetsItsDeadlineAndSupervisesIt) {
    wdg_.setTaskRequired(WatchdogTask::Sensors, true);
    clock_.advanceMs(50000u);
    wdg_.checkin(WatchdogTask::Sensors);

    // Newly required task starts fresh at current timestamp
    wdg_.setTaskRequired(WatchdogTask::Watering, true);
    EXPECT_CALL(hw_wdg_, kick()).Times(1);
    EXPECT_TRUE(wdg_.evaluateAndKick());

    // Advance past Watering 20 s timeout without Watering checkin
    clock_.advanceMs(10000u);
    wdg_.checkin(WatchdogTask::Sensors);
    clock_.advanceMs(11000u);
    wdg_.checkin(WatchdogTask::Sensors);

    EXPECT_CALL(hw_wdg_, kick()).Times(0);
    EXPECT_FALSE(wdg_.evaluateAndKick());
    EXPECT_NE(wdg_.stalledMask() & static_cast<uint8_t>(1u << static_cast<uint8_t>(WatchdogTask::Watering)), 0u);
}

} // namespace
