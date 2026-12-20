#pragma once

#include <compare>
#include <cstdint>
#include <iosfwd>
#include <optional>
#include <string>
#include <string_view>

namespace orderbook {

// A price stored as a whole number of ticks, never as a floating-point value.
//
// What one tick is worth is a property of the instrument, not of this type:
// with `decimals = 2`, Price{10125} means 101.25. Keeping prices as integers
// makes equality exact (two orders at "the same price" really compare equal),
// makes them usable as map keys, and keeps comparisons to a single integer
// instruction.
//
// Signed because some instruments (calendar spreads, and famously WTI crude in
// April 2020) trade at negative prices. Whether a negative price is acceptable
// for an order is a business rule, checked in validate() in types.hpp.
struct Price {
    std::int64_t ticks{0};

    constexpr Price() = default;
    constexpr explicit Price(std::int64_t t) noexcept : ticks(t) {}

    friend constexpr auto operator<=>(const Price&, const Price&) = default;
};

// Largest supported number of decimal places. 10^18 is the largest power of
// ten that fits in an int64_t.
inline constexpr int kMaxPriceDecimals = 18;

// Parses a decimal string such as "101.25" into ticks, where one tick is
// 10^-decimals. Accepted grammar: an optional '-', one or more digits, then
// optionally '.' followed by one or more digits.
//
// Returns std::nullopt instead of rounding or guessing when:
//   - the text doesn't match the grammar (empty, "+1", ".5", "1.", "1e3", " 1"),
//   - it has more fractional digits than `decimals` and the extra ones are not
//     all zero ("101.255" with decimals = 2; "101.250" is fine),
//   - the value doesn't fit in int64_t ticks,
//   - `decimals` is outside [0, kMaxPriceDecimals].
[[nodiscard]] std::optional<Price> parse_price(std::string_view text, int decimals);

// Formats ticks back to a decimal string with exactly `decimals` fractional
// digits, e.g. Price{10125} with decimals = 2 gives "101.25". For any Price,
// parse_price(format_price(p, d), d) == p. Throws std::invalid_argument if
// `decimals` is outside [0, kMaxPriceDecimals].
[[nodiscard]] std::string format_price(Price price, int decimals);

// Lets GoogleTest print readable values in assertion failures.
std::ostream& operator<<(std::ostream& os, Price price);

}  // namespace orderbook
