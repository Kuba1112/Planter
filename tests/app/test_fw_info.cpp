#include <gtest/gtest.h>

#include <cstring>

#include "fw_info.hpp"

namespace {

TEST(FwInfoTest, HeaderHasValidMagicSizeAndVersionStrings) {
    EXPECT_EQ(sizeof(app::FwHeader), 64u);
    EXPECT_EQ(app::kFwHeader.magic, app::FwHeader::kMagic);
    EXPECT_EQ(app::kFwHeader.header_version, app::FwHeader::kHeaderVersion);
    EXPECT_GE(app::kFwHeader.hw_revision, 1u);
    EXPECT_STREQ(app::kFwHeader.product, "PlanterF103");
    EXPECT_GT(std::strlen(app::kFwHeader.git_sha), 0u);
    EXPECT_EQ(app::kFwHeader.version_str[0], 'v');
}

} // namespace
