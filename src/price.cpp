#include "orderbook/price.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <ostream>
#include <stdexcept>

namespace orderbook {

namespace {

constexpr std::int64_t pow10(int exponent) noexcept {
    std::int64_t result = 1;
    for (int i = 0; i < exponent; ++i) {
        result *= 10;
    }
    return result;
}

constexpr bool is_digit(char c) noexcept {
    return c >= '0' && c <= '9';
}

// Largest magnitude parse_price will accumulate. This is |INT64_MIN|, which is
// one larger than INT64_MAX, because a negative price is allowed to reach
// INT64_MIN even though the matching positive value does not fit in int64_t.
constexpr std::uint64_t kMaxMagnitude =
    static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()) + 1;

// value = value * 10 + digit, refusing instead of wrapping. Unsigned overflow
// wraps in C++, so the check has to happen before the arithmetic, not after.
constexpr bool append_digit(std::uint64_t& value, int digit) noexcept {
    if (value > (kMaxMagnitude - static_cast<std::uint64_t>(digit)) / 10) {
        return false;
    }
    value = value * 10 + static_cast<std::uint64_t>(digit);
    return true;
}

}  // namespace

std::optional<Price> parse_price(std::string_view text, int decimals) {
    if (decimals < 0 || decimals > kMaxPriceDecimals) {
        return std::nullopt;
    }
    const auto wanted_fraction_digits = static_cast<std::size_t>(decimals);

    bool negative = false;
    if (!text.empty() && text.front() == '-') {
        negative = true;
        text.remove_prefix(1);
    }

    const std::size_t dot = text.find('.');
    const std::string_view integer_part = text.substr(0, dot);
    const std::string_view fraction_part =
        dot == std::string_view::npos ? std::string_view{} : text.substr(dot + 1);

    if (integer_part.empty()) {
        return std::nullopt;  // "", "-", ".5"
    }
    if (dot != std::string_view::npos && fraction_part.empty()) {
        return std::nullopt;  // "1."
    }

    std::uint64_t magnitude = 0;
    for (const char c : integer_part) {
        if (!is_digit(c) || !append_digit(magnitude, c - '0')) {
            return std::nullopt;
        }
    }

    for (std::size_t i = 0; i < fraction_part.size(); ++i) {
        const char c = fraction_part[i];
        if (!is_digit(c)) {
            return std::nullopt;  // also catches a second '.'
        }
        if (i < wanted_fraction_digits) {
            if (!append_digit(magnitude, c - '0')) {
                return std::nullopt;
            }
        } else if (c != '0') {
            return std::nullopt;  // finer than one tick; refuse to round
        }
    }

    // "101.2" with two decimals is 10120 ticks: pad the missing digits.
    for (std::size_t i = fraction_part.size(); i < wanted_fraction_digits; ++i) {
        if (!append_digit(magnitude, 0)) {
            return std::nullopt;
        }
    }

    constexpr auto kMaxPositive =
        static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
    if (!negative) {
        if (magnitude > kMaxPositive) {
            return std::nullopt;
        }
        return Price{static_cast<std::int64_t>(magnitude)};
    }
    if (magnitude == kMaxMagnitude) {
        return Price{std::numeric_limits<std::int64_t>::min()};
    }
    return Price{-static_cast<std::int64_t>(magnitude)};
}

std::string format_price(Price price, int decimals) {
    if (decimals < 0 || decimals > kMaxPriceDecimals) {
        throw std::invalid_argument("format_price: decimals out of range");
    }

    const auto scale = static_cast<std::uint64_t>(pow10(decimals));
    const bool negative = price.ticks < 0;
    // Negating in unsigned arithmetic is well defined even for INT64_MIN,
    // whose positive value doesn't fit in int64_t.
    const auto raw = static_cast<std::uint64_t>(price.ticks);
    const std::uint64_t magnitude = negative ? 0 - raw : raw;

    std::string out = negative ? "-" : "";
    out += std::to_string(magnitude / scale);
    if (decimals > 0) {
        const std::string fraction = std::to_string(magnitude % scale);
        out += '.';
        out.append(static_cast<std::size_t>(decimals) - fraction.size(), '0');
        out += fraction;
    }
    return out;
}

std::ostream& operator<<(std::ostream& os, Price price) {
    return os << "Price{" << price.ticks << " ticks}";
}

}  // namespace orderbook
