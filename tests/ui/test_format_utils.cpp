#include <gtest/gtest.h>

#include <climits>
#include <cstdint>
#include <cstring>

#include "format_utils.hpp"

namespace {

TEST(FormatUtilsTest, FormatsZeroAndPositiveUnsignedIntegers) {
    char buf[16];
    ui::BufWriter w(buf, sizeof(buf));
    w.appendUInt(0u).appendChar(',').appendUInt(42u).appendChar(',').appendUInt(UINT32_MAX);
    EXPECT_STREQ(buf, "0,42,4294967295");
    EXPECT_FALSE(w.truncated());
    EXPECT_EQ(w.length(), std::strlen(buf));
}

TEST(FormatUtilsTest, FormatsZeroPaddedUnsignedIntegers) {
    char buf[16];
    ui::BufWriter w(buf, sizeof(buf));
    w.appendUInt(3u).appendChar('.').appendUInt(5u, 2u, '0').appendStr("V");
    EXPECT_STREQ(buf, "3.05V");
    EXPECT_FALSE(w.truncated());

    char buf2[16];
    ui::BufWriter w2(buf2, sizeof(buf2));
    w2.appendUInt(123u, 2u, '0');
    EXPECT_STREQ(buf2, "123");
}

TEST(FormatUtilsTest, FormatsSignedIntegersIncludingInt32MinAndMax) {
    char buf[32];
    ui::BufWriter w(buf, sizeof(buf));
    w.appendInt(INT32_MIN).appendChar('/').appendInt(-1).appendChar('/').appendInt(0).appendChar('/').appendInt(INT32_MAX);
    EXPECT_STREQ(buf, "-2147483648/-1/0/2147483647");
    EXPECT_FALSE(w.truncated());
}

TEST(FormatUtilsTest, FormatsHex32WithAndWithoutPrefix) {
    char buf[32];
    ui::BufWriter w(buf, sizeof(buf));
    w.appendHex32(0x08004A1Cu, true).appendChar(' ').appendHex32(0x0000000Au, false);
    EXPECT_STREQ(buf, "0x08004A1C 0000000A");
    EXPECT_FALSE(w.truncated());
}

TEST(FormatUtilsTest, TruncatesSafelyWithoutBufferOverflow) {
    char guard_buf[8];
    std::memset(guard_buf, 0x5A, sizeof(guard_buf));

    ui::BufWriter w(guard_buf, 5u);
    w.appendStr("HelloWorld");
    EXPECT_STREQ(guard_buf, "Hell");
    EXPECT_EQ(w.length(), 4u);
    EXPECT_TRUE(w.truncated());
    /* Canary bytes beyond capacity must remain untouched */
    EXPECT_EQ(guard_buf[5], 0x5A);
    EXPECT_EQ(guard_buf[6], 0x5A);
    EXPECT_EQ(guard_buf[7], 0x5A);
}

TEST(FormatUtilsTest, HandlesNullAndZeroOrOneCapacityGracefully) {
    ui::BufWriter w_null(nullptr, 10u);
    w_null.appendStr("abc").appendInt(-5);
    EXPECT_TRUE(w_null.truncated());
    EXPECT_STREQ(w_null.c_str(), "");

    char single[2] = {'X', 0x5A};
    ui::BufWriter w_one(single, 1u);
    w_one.appendStr("abc");
    EXPECT_EQ(single[0], '\0');
    EXPECT_EQ(single[1], 0x5A);
    EXPECT_TRUE(w_one.truncated());

    char buf[8];
    ui::BufWriter w_str(buf, sizeof(buf));
    w_str.appendStr(nullptr).appendStr("ok");
    EXPECT_STREQ(buf, "ok");
    EXPECT_FALSE(w_str.truncated());
}

} // namespace
