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

} // namespace
