#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <vector>

#include "fakes/fff_hal.hpp"
#include "pump_actuator.hpp"

namespace {

TIM_TypeDef* g_tim_regs = nullptr;
std::vector<uint32_t> g_ccr4_samples;

osStatus_t captureRampStep(uint32_t /*ticks*/) {
    if (g_tim_regs != nullptr) {
        g_ccr4_samples.push_back(static_cast<uint32_t>(g_tim_regs->CCR4));
    }
    return osOK;
}

class PumpActuatorTest : public ::testing::Test {
protected:
    void SetUp() override {
        test_fakes::resetHalFakes();
        g_tim_regs = &tim_regs_;
        g_ccr4_samples.clear();
        htim_.Instance = &tim_regs_;
    }

    TIM_TypeDef tim_regs_{};
    TIM_HandleTypeDef htim_{};
};

TEST_F(PumpActuatorTest, SoftStartRampsDutyMonotonicallyToFullAndStopZerosChannel) {
    osDelay_fake.custom_fake = captureRampStep;

    bsp::PumpActuator pump(&htim_, TIM_CHANNEL_4);
    pump.softStart();

    EXPECT_EQ(HAL_TIM_PWM_Start_fake.call_count, 1u);
    EXPECT_EQ(HAL_TIM_PWM_Start_fake.arg1_val, static_cast<uint32_t>(TIM_CHANNEL_4));
    ASSERT_EQ(g_ccr4_samples.size(), 100u); // 0, 10, 20, ..., 990
    EXPECT_EQ(g_ccr4_samples.front(), 0u);
    EXPECT_EQ(g_ccr4_samples.back(), 990u);
    for (size_t i = 1u; i < g_ccr4_samples.size(); ++i) {
        EXPECT_GT(g_ccr4_samples[i], g_ccr4_samples[i - 1u]);
    }
    EXPECT_EQ(tim_regs_.CCR4, 999u);

    pump.stop();
    EXPECT_EQ(tim_regs_.CCR4, 0u);
    EXPECT_EQ(HAL_TIM_PWM_Stop_fake.call_count, 1u);
}

} // namespace
