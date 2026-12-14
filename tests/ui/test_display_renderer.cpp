#include <gtest/gtest.h>

#include <cstdint>

#include "display_renderer.hpp"
#include "fakes/fff_display.hpp"

namespace {

class DisplayRendererTest : public ::testing::Test {
protected:
    void SetUp() override {
        disp_.reset();
    }

    test_fakes::FffDisplay disp_{};
};

TEST_F(DisplayRendererTest, InitialFlushSendsAllEightPagesAndClearsDirtyMask) {
    ui::DisplayRenderer renderer(disp_.handle());
    EXPECT_EQ(renderer.dirtyPages(), 0xFFu);

    renderer.flush();
    EXPECT_EQ(renderer.dirtyPages(), 0x00u);
    ASSERT_EQ(disp_.writes().size(), 8u);
    for (uint8_t p = 0u; p < 8u; ++p) {
        EXPECT_EQ(disp_.writes()[p].page, p);
        EXPECT_EQ(disp_.writes()[p].col, ui::DisplayRenderer::kSh1106ColOffset);
        EXPECT_EQ(disp_.writes()[p].data.size(), 128u);
    }

    // Second flush with no modifications sends nothing
    disp_.clearCapturedWrites();
    renderer.flush();
    EXPECT_TRUE(disp_.writes().empty());
}

TEST_F(DisplayRendererTest, SetPixelMarksOnlyAffectedPageDirtyAndClipsBounds) {
    ui::DisplayRenderer renderer(disp_.handle());
    renderer.flush();
    disp_.clearCapturedWrites();

    // Out-of-bounds pixels must be safely ignored
    renderer.setPixel(-1, 0);
    renderer.setPixel(128, 0);
    renderer.setPixel(0, -1);
    renderer.setPixel(0, 64);
    EXPECT_EQ(renderer.dirtyPages(), 0x00u);

    // Set pixel at (x=10, y=19) -> page 2 (19 >> 3), bit 3 (19 & 7)
    renderer.setPixel(10, 19, ui::PixelMode::Set);
    EXPECT_EQ(renderer.dirtyPages(), static_cast<uint8_t>(1u << 2u));

    renderer.flush();
    ASSERT_EQ(disp_.writes().size(), 1u);
    EXPECT_EQ(disp_.writes()[0].page, 2u);
    EXPECT_EQ(disp_.writes()[0].data[10], static_cast<uint8_t>(1u << 3u));

    // Setting the same pixel again does not mark dirty
    renderer.setPixel(10, 19, ui::PixelMode::Set);
    EXPECT_EQ(renderer.dirtyPages(), 0x00u);

    // Inverting clears the pixel and marks page 2 dirty again
    renderer.setPixel(10, 19, ui::PixelMode::Invert);
    EXPECT_EQ(renderer.dirtyPages(), static_cast<uint8_t>(1u << 2u));
    EXPECT_EQ(renderer.framebuffer()[2u * 128u + 10u], 0x00u);
}

TEST_F(DisplayRendererTest, SleepAndWakeupInvokeDisplayDriverAndInvalidatePages) {
    ui::DisplayRenderer renderer(disp_.handle());
    renderer.flush();
    EXPECT_EQ(renderer.dirtyPages(), 0x00u);

    renderer.sleep();
    EXPECT_EQ(fake_display_sleep_fake.call_count, 1u);

    renderer.wakeup();
    EXPECT_EQ(fake_display_wakeup_fake.call_count, 1u);
    EXPECT_EQ(renderer.dirtyPages(), 0xFFu);
}

TEST_F(DisplayRendererTest, RenderHomeScreenProducesNonEmptyFramebuffer) {
    ui::DisplayRenderer renderer(disp_.handle());
    renderer.flush();
    disp_.clearCapturedWrites();

    renderer.renderHomeScreen("Monstera", 85u, 2345, 55u, 42u, 30u);
    renderer.flush();

    EXPECT_FALSE(disp_.writes().empty());
    bool any_pixel_set = false;
    for (uint8_t byte : renderer.framebuffer()) {
        if (byte != 0u) {
            any_pixel_set = true;
            break;
        }
    }
    EXPECT_TRUE(any_pixel_set);
}

TEST_F(DisplayRendererTest, RenderWateringFaultScreenPopulatesFramebufferAndFlushes) {
    ui::DisplayRenderer renderer(disp_.handle());
    renderer.flush();
    disp_.clearCapturedWrites();

    renderer.renderWateringFaultScreen("Low Battery", "Watering disabled", "Planter needs", "charging");
    renderer.flush();

    EXPECT_FALSE(disp_.writes().empty());
    bool any_pixel_set = false;
    for (uint8_t byte : renderer.framebuffer()) {
        if (byte != 0u) {
            any_pixel_set = true;
            break;
        }
    }
    EXPECT_TRUE(any_pixel_set);
}

TEST_F(DisplayRendererTest, RenderDiagnosticsScreenHandlesNoFaultAndHexPc) {
    ui::DisplayRenderer renderer(disp_.handle());
    renderer.flush();
    disp_.clearCapturedWrites();

    ui::DiagnosticsInfo info{};
    info.fw_version = "v1.0.0-54b1feb";
    info.last_reset = "POR";
    info.reset_count = 1u;
    info.last_fault_pc = 0u;
    info.i2c_recoveries = 0u;
    info.i2c_errors = 0u;

    renderer.renderDiagnosticsScreen(info);
    renderer.flush();
    EXPECT_FALSE(disp_.writes().empty());
    const auto fb_no_fault = renderer.framebuffer();

    disp_.clearCapturedWrites();
    info.last_reset = "HFAULT";
    info.reset_count = 3u;
    info.last_fault_pc = 0x08004A1Cu;
    info.i2c_recoveries = 2u;
    info.i2c_errors = 5u;

    renderer.renderDiagnosticsScreen(info);
    renderer.flush();
    EXPECT_FALSE(disp_.writes().empty());
    EXPECT_NE(renderer.framebuffer(), fb_no_fault);
}

} // namespace
