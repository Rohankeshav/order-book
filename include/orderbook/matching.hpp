#pragma once

#include <optional>
#include <vector>

#include "orderbook/book.hpp"
#include "orderbook/types.hpp"

namespace orderbook {

// Result of submitting one order to the matching engine.
struct SubmitResult {
    // Set when the order was refused before any matching. The book is unchanged
    // and `trades` is empty.
    std::optional<BookError> error;

    // Fills, in the order they happened. Each trade is at the resting order's
    // price. One incoming order can produce several trades.
    std::vector<Trade> trades;

    // Size that did not fill. For a limit order this remainder rests on the
    // book. For a market order it is cancelled: market orders never rest.
    Quantity unfilled;

    // True when a limit remainder was placed on the book.
    bool rested{false};

    [[nodiscard]] bool accepted() const noexcept { return !error.has_value(); }
};

// Matches incoming orders against an OrderBook.
//
// A limit buy matches while the best ask is at or below its limit price. A
// limit sell matches while the best bid is at or above its limit price. A
// market order matches at whatever prices are available, and any unfilled
// size is cancelled rather than rested.
//
// Within a price, the oldest resting order fills first. The trade price is the
// resting order's price, which is the exchange convention: the order that was
// already waiting set the price.
//
// The book is kept uncrossed: an incoming limit order matches before any
// remainder is allowed to rest.
class MatchingEngine {
  public:
    [[nodiscard]] SubmitResult submit(const Order& order);

    [[nodiscard]] std::optional<BookError> cancel(OrderId id);

    // Same priority rule as OrderBook::modify. A size decrease at the same
    // price cannot create a cross, so it is applied in place. Any other change
    // is a cancel followed by a new submit, so a price that crosses the book
    // matches instead of resting through it.
    [[nodiscard]] SubmitResult modify(OrderId id, Price new_price, Quantity new_quantity);

    [[nodiscard]] const OrderBook& book() const noexcept { return book_; }

  private:
    OrderBook book_;

    void match(const Order& aggressor, Quantity& remaining, std::vector<Trade>& trades);
    [[nodiscard]] bool crosses(const Order& aggressor, Price resting_price) const;
};

}  // namespace orderbook
