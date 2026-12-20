#include "orderbook/price.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

namespace orderbook {
namespace {

TEST(PriceTest, DefaultIsZeroTicks) {
    EXPECT_EQ(Price{}.ticks, 0);
}

TEST(PriceTest, OrdersByTicks) {
    EXPECT_LT(Price{100}, Price{101});
    EXPECT_GT(Price{-1}, Price{-2});
    EXPECT_EQ(Price{42}, Price{42});
    EXPECT_NE(Price{42}, Price{43});
}

// The classic reason not to use double: 0.1 + 0.2 != 0.3 in binary floating
// point. In ticks the same sum is exact.
TEST(PriceTest, TickArithmeticIsExactWhereDoubleIsNot) {
    const Price a = *parse_price("0.10", 2);
    const Price b = *parse_price("0.20", 2);
    const Price c = *parse_price("0.30", 2);
    EXPECT_EQ(Price{a.ticks + b.ticks}, c);
}

struct ParseCase {
    std::string_view text;
    int decimals;
    std::int64_t expected_ticks;
};

class ParsePriceValid : public ::testing::TestWithParam<ParseCase> {};

TEST_P(ParsePriceValid, ParsesToExpectedTicks) {
    const ParseCase& c = GetParam();
    const std::optional<Price> parsed = parse_price(c.text, c.decimals);
    ASSERT_TRUE(parsed.has_value()) << "text=\"" << c.text << "\" decimals=" << c.decimals;
    EXPECT_EQ(parsed->ticks, c.expected_ticks);
}

// clang-format off
INSTANTIATE_TEST_SUITE_P(
    Cases, ParsePriceValid,
    ::testing::Values(ParseCase{"101.25", 2, 10125},
                      ParseCase{"101", 2, 10100},        // no fraction
                      ParseCase{"101.2", 2, 10120},      // short fraction is padded
                      ParseCase{"101.250", 2, 10125},    // trailing zeros beyond a tick
                      ParseCase{"0.01", 2, 1},           // one tick
                      ParseCase{"0", 2, 0},
                      ParseCase{"-0", 2, 0},
                      ParseCase{"-3.75", 2, -375},       // negative prices exist
                      ParseCase{"007.50", 2, 750},       // leading zeros
                      ParseCase{"42", 0, 42},            // whole-number ticks
                      ParseCase{"42.000", 0, 42},
                      ParseCase{"1.2345", 4, 12345},     // FX-style four decimals
                      ParseCase{"9223372036854775807", 0,
                                std::numeric_limits<std::int64_t>::max()},
                      ParseCase{"9.223372036854775807", 18,
                                std::numeric_limits<std::int64_t>::max()},
                      ParseCase{"-9223372036854775808", 0,
                                std::numeric_limits<std::int64_t>::min()},
                      ParseCase{"-92233720368547758.08", 2,
                                std::numeric_limits<std::int64_t>::min()}));
// clang-format on

struct RejectCase {
    std::string_view text;
    int decimals;
};

class ParsePriceInvalid : public ::testing::TestWithParam<RejectCase> {};

TEST_P(ParsePriceInvalid, ReturnsNullopt) {
    const RejectCase& c = GetParam();
    EXPECT_EQ(parse_price(c.text, c.decimals), std::nullopt)
        << "text=\"" << c.text << "\" decimals=" << c.decimals;
}

// clang-format off
INSTANTIATE_TEST_SUITE_P(
    Cases, ParsePriceInvalid,
    ::testing::Values(RejectCase{"", 2},
                      RejectCase{"-", 2},
                      RejectCase{".5", 2},                  // no integer digit
                      RejectCase{"1.", 2},                  // dot with no fraction
                      RejectCase{"+1", 2},                  // explicit plus not allowed
                      RejectCase{"--1", 2},
                      RejectCase{" 1", 2},                  // no whitespace trimming
                      RejectCase{"1 ", 2},
                      RejectCase{"1,000.00", 2},            // no thousands separators
                      RejectCase{"1.2.3", 2},
                      RejectCase{"1e3", 2},                 // no exponents
                      RejectCase{"abc", 2},
                      RejectCase{"101.255", 2},             // finer than a tick: never round
                      RejectCase{"0.001", 2},
                      RejectCase{"9223372036854775808", 0}, // INT64_MAX + 1
                      RejectCase{"92233720368547758.08", 2},
                      RejectCase{"-9223372036854775809", 0}, // INT64_MIN - 1
                      RejectCase{"1", -1},                  // decimals out of range
                      RejectCase{"1", 19}));
// clang-format on

TEST(FormatPriceTest, FormatsWithExactDecimals) {
    EXPECT_EQ(format_price(Price{10125}, 2), "101.25");
    EXPECT_EQ(format_price(Price{10120}, 2), "101.20");
    EXPECT_EQ(format_price(Price{1}, 2), "0.01");
    EXPECT_EQ(format_price(Price{0}, 2), "0.00");
    EXPECT_EQ(format_price(Price{-5}, 2), "-0.05");
    EXPECT_EQ(format_price(Price{-375}, 2), "-3.75");
    EXPECT_EQ(format_price(Price{42}, 0), "42");
    EXPECT_EQ(format_price(Price{12345}, 4), "1.2345");
}

TEST(FormatPriceTest, HandlesInt64Extremes) {
    EXPECT_EQ(format_price(Price{std::numeric_limits<std::int64_t>::max()}, 2),
              "92233720368547758.07");
    // INT64_MIN has no positive counterpart in int64_t; formatting must not overflow.
    EXPECT_EQ(format_price(Price{std::numeric_limits<std::int64_t>::min()}, 2),
              "-92233720368547758.08");
}

TEST(FormatPriceTest, RejectsDecimalsOutOfRange) {
    EXPECT_THROW((void)format_price(Price{1}, -1), std::invalid_argument);
    EXPECT_THROW((void)format_price(Price{1}, kMaxPriceDecimals + 1), std::invalid_argument);
}

TEST(FormatPriceTest, RoundTripsThroughParse) {
    for (const std::int64_t ticks :
         {std::int64_t{0}, std::int64_t{1}, std::int64_t{-1}, std::int64_t{10125},
          std::int64_t{-999999}, std::numeric_limits<std::int64_t>::max(),
          std::numeric_limits<std::int64_t>::min()}) {
        for (const int decimals : {0, 2, 4, 8}) {
            const Price original{ticks};
            const std::string text = format_price(original, decimals);
            EXPECT_EQ(parse_price(text, decimals), original) << text;
        }
    }
}

}  // namespace
}  // namespace orderbook
