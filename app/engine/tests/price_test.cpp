#include <gtest/gtest.h>

#include "config.hpp"

using minix::parse_tick;
using minix::round_to_tick;
using minix::to_units;

TEST(Price, ConvertsToExactUnits) {
    EXPECT_EQ(to_units(101.25), 1012500);
    EXPECT_EQ(to_units(0.0001), 1);
    EXPECT_EQ(to_units(101.255), 1012550);  // 101.255 is not exact in binary; still rounds right
}

TEST(Price, RoundsHalfUpToDefaultTick) {
    const std::int64_t tick = to_units(0.01);
    EXPECT_EQ(round_to_tick(to_units(101.25), tick), to_units(101.25));
    EXPECT_EQ(round_to_tick(to_units(101.254), tick), to_units(101.25));
    EXPECT_EQ(round_to_tick(to_units(101.255), tick), to_units(101.26));
}

TEST(Price, WrongTickChangesPrices) {
    // This is the bad-config demo: 0.05 instead of 0.01 moves prices, nothing crashes.
    const std::int64_t tick = to_units(0.05);
    EXPECT_EQ(round_to_tick(to_units(101.27), tick), to_units(101.25));
    EXPECT_EQ(round_to_tick(to_units(101.28), tick), to_units(101.30));
    EXPECT_EQ(round_to_tick(to_units(101.275), tick), to_units(101.30));
}

TEST(Price, ParsesTickSize) {
    EXPECT_EQ(parse_tick(nullptr), to_units(0.01));
    EXPECT_EQ(parse_tick(""), to_units(0.01));
    EXPECT_EQ(parse_tick("0.05"), to_units(0.05));
    EXPECT_EQ(parse_tick("1"), to_units(1.0));
}

TEST(Price, RejectsBadTickSize) {
    EXPECT_FALSE(parse_tick("0").has_value());
    EXPECT_FALSE(parse_tick("-0.01").has_value());
    EXPECT_FALSE(parse_tick("abc").has_value());
    EXPECT_FALSE(parse_tick("0.01x").has_value());
    EXPECT_FALSE(parse_tick("0.00001").has_value());  // finer than 0.0001
}
