#include <gtest/gtest.h>

#include "system_coordinator.hpp"

namespace {

TEST(SystemCoordinatorTest, InitialStateIsAwake) {
    app::SystemCoordinator coord;
    EXPECT_EQ(coord.mode(), app::DeviceMode::Awake);
    EXPECT_TRUE(coord.isAwake());
    EXPECT_FALSE(coord.isSleeping());
    EXPECT_FALSE(coord.isWatering());
}

TEST(SystemCoordinatorTest, AwakeAndSleepingTransitions) {
    app::SystemCoordinator coord;

    // Waking when already awake returns false
    EXPECT_FALSE(coord.wakeFromSleep());

    // Enter sleep from awake succeeds
    EXPECT_TRUE(coord.enterSleep());
    EXPECT_TRUE(coord.isSleeping());
    EXPECT_FALSE(coord.isAwake());

    // Entering sleep again returns false
    EXPECT_FALSE(coord.enterSleep());

    // Waking from sleep returns true once
    EXPECT_TRUE(coord.wakeFromSleep());
    EXPECT_TRUE(coord.isAwake());
    EXPECT_FALSE(coord.wakeFromSleep());
}

TEST(SystemCoordinatorTest, WateringBlocksSleepAndReturnsToAwake) {
    app::SystemCoordinator coord;

    coord.beginWatering();
    EXPECT_TRUE(coord.isWatering());
    EXPECT_TRUE(coord.isAwake());
    EXPECT_FALSE(coord.isSleeping());

    // Cannot enter sleep while watering
    EXPECT_FALSE(coord.enterSleep());
    EXPECT_TRUE(coord.isWatering());

    // Ending watering returns to Awake and allows sleep again
    coord.endWatering();
    EXPECT_EQ(coord.mode(), app::DeviceMode::Awake);
    EXPECT_TRUE(coord.enterSleep());

    // Watering can also start directly from Sleeping
    coord.beginWatering();
    EXPECT_TRUE(coord.isWatering());
    coord.endWatering();
    EXPECT_EQ(coord.mode(), app::DeviceMode::Awake);
}

TEST(SystemCoordinatorTest, ButtonIrqDebouncesBounceAndGuardsPostWakeupMenuOpens) {
    app::SystemCoordinator coord;
    bool woke = false;

    // First click while awake accepted
    EXPECT_TRUE(coord.acceptButtonIrq(1000u, woke));
    EXPECT_FALSE(woke);

    // Contact bounce 30 ms later (< 80 ms) rejected
    EXPECT_FALSE(coord.acceptButtonIrq(1030u, woke));

    // Distinct press 100 ms later (>= 80 ms) accepted
    EXPECT_TRUE(coord.acceptButtonIrq(1100u, woke));

    // Enter sleep; immediate wakeup edge must ALWAYS succeed even if tick didn't advance in STOP
    ASSERT_TRUE(coord.enterSleep());
    EXPECT_TRUE(coord.acceptButtonIrq(1105u, woke));
    EXPECT_TRUE(woke);
    EXPECT_TRUE(coord.isAwake());

    // Bounce / release edge 120 ms after wakeup (< 250 ms guard) rejected so menu does not open
    EXPECT_FALSE(coord.acceptButtonIrq(1225u, woke));
    EXPECT_FALSE(woke);

    // Intentional press 300 ms after wakeup (>= 250 ms guard) accepted
    EXPECT_TRUE(coord.acceptButtonIrq(1405u, woke));
    EXPECT_FALSE(woke);
}

} // namespace
