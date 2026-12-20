#pragma once

#include <compare>
#include <cstdint>
#include <iosfwd>
#include <optional>
#include <string_view>

#include "orderbook/price.hpp"

namespace orderbook {

// Order ids and quantities are wrapped in their own structs, like Price, so
// that the compiler rejects mixed-up arguments: Order::limit(id, side, qty,
// price) does not compile. Each wrapper is a single integer, so there is no
// runtime cost.

struct OrderId {
    std::uint64_t value{0};

    constexpr OrderId() = default;
    constexpr explicit OrderId(std::uint64_t v) noexcept : value(v) {}

    friend constexpr auto operator<=>(const OrderId&, const OrderId&) = default;
};

// Signed on purpose. Quantities get subtracted during matching (remaining -=
// filled); with an unsigned type a bug there silently wraps to ~1.8e19 shares,
// while a signed type goes negative, which validation and assertions catch.
struct Quantity {
    std::int64_t value{0};

    constexpr Quantity() = default;
    constexpr explicit Quantity(std::int64_t v) noexcept : value(v) {}

    friend constexpr auto operator<=>(const Quantity&, const Quantity&) = default;
};

enum class Side : std::uint8_t { Buy, Sell };

[[nodiscard]] constexpr Side opposite(Side side) noexcept {
    return side == Side::Buy ? Side::Sell : Side::Buy;
}

enum class OrderType : std::uint8_t {
    Limit,   // rests on the book at its price if it can't fill immediately
    Market,  // fills against whatever is on the book; never rests
};

// An order as submitted. `quantity` is the full size requested; tracking how
// much is still open belongs to the book (M2) and the matching engine (M3).
//
// A market order has no price. Rather than std::optional<Price>, which would
// double the size of the field, market orders carry Price{0}; that value can't
// be mistaken for a real limit price because validate() requires limit prices
// to be positive. Build orders with Order::limit / Order::market so that rule
// is applied for you.
struct Order {
    OrderId id;
    Price price;
    Quantity quantity;
    Side side{Side::Buy};
    OrderType type{OrderType::Limit};

    [[nodiscard]] static constexpr Order limit(OrderId id, Side side, Price price,
                                               Quantity quantity) noexcept {
        return Order{id, price, quantity, side, OrderType::Limit};
    }

    [[nodiscard]] static constexpr Order market(OrderId id, Side side, Quantity quantity) noexcept {
        return Order{id, Price{0}, quantity, side, OrderType::Market};
    }

    friend constexpr bool operator==(const Order&, const Order&) = default;
};

// A fill between an incoming (aggressor) order and an order already resting
// on the book. By exchange convention the trade happens at the resting order's
// price; the aggressor's side says whether buyers or sellers crossed the spread.
struct Trade {
    OrderId aggressor_id;
    OrderId resting_id;
    Price price;
    Quantity quantity;
    Side aggressor_side{Side::Buy};

    friend constexpr bool operator==(const Trade&, const Trade&) = default;
};

enum class OrderError : std::uint8_t {
    NonPositiveQuantity,
    NonPositiveLimitPrice,
    MarketOrderHasPrice,
};

// Checks the rules every order must satisfy before it reaches the book.
// Returns std::nullopt when the order is valid.
[[nodiscard]] constexpr std::optional<OrderError> validate(const Order& order) noexcept {
    if (order.quantity.value <= 0) {
        return OrderError::NonPositiveQuantity;
    }
    switch (order.type) {
        case OrderType::Limit:
            if (order.price.ticks <= 0) {
                return OrderError::NonPositiveLimitPrice;
            }
            break;
        case OrderType::Market:
            if (order.price != Price{0}) {
                return OrderError::MarketOrderHasPrice;
            }
            break;
    }
    return std::nullopt;
}

[[nodiscard]] std::string_view to_string(Side side) noexcept;
[[nodiscard]] std::string_view to_string(OrderType type) noexcept;
[[nodiscard]] std::string_view to_string(OrderError error) noexcept;

std::ostream& operator<<(std::ostream& os, OrderId id);
std::ostream& operator<<(std::ostream& os, Quantity quantity);
std::ostream& operator<<(std::ostream& os, Side side);
std::ostream& operator<<(std::ostream& os, OrderType type);
std::ostream& operator<<(std::ostream& os, OrderError error);
std::ostream& operator<<(std::ostream& os, const Order& order);
std::ostream& operator<<(std::ostream& os, const Trade& trade);

}  // namespace orderbook
