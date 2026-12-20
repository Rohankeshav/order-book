#include "orderbook/matching.hpp"

namespace orderbook {

bool MatchingEngine::crosses(const Order& aggressor, Price resting_price) const {
    if (aggressor.type == OrderType::Market) {
        return true;
    }
    if (aggressor.side == Side::Buy) {
        return aggressor.price >= resting_price;
    }
    return aggressor.price <= resting_price;
}

void MatchingEngine::match(const Order& aggressor, Quantity& remaining,
                           std::vector<Trade>& trades) {
    const Side opposite_side = opposite(aggressor.side);
    while (remaining.value > 0) {
        const std::optional<RestingOrder> resting = book_.front(opposite_side);
        if (!resting.has_value() || !crosses(aggressor, resting->price)) {
            break;
        }
        const std::int64_t fill =
            remaining.value < resting->quantity.value ? remaining.value : resting->quantity.value;
        trades.push_back(
            Trade{aggressor.id, resting->id, resting->price, Quantity{fill}, aggressor.side});
        book_.fill_front(opposite_side, Quantity{fill});
        remaining.value -= fill;
    }
}

SubmitResult MatchingEngine::submit(const Order& order) {
    SubmitResult result;
    if (order.type == OrderType::Market) {
        if (order.quantity.value <= 0) {
            result.error = BookError::InvalidOrder;
            return result;
        }
    } else if (validate(order).has_value()) {
        result.error = BookError::InvalidOrder;
        return result;
    }
    if (book_.contains(order.id)) {
        result.error = BookError::DuplicateOrderId;
        return result;
    }

    Quantity remaining = order.quantity;
    match(order, remaining, result.trades);
    result.unfilled = remaining;

    if (order.type == OrderType::Limit && remaining.value > 0) {
        // Remainder rests at the limit price. The id is free: matching never
        // leaves the incoming id on the book, and we rejected duplicates above.
        const Order rest = Order::limit(order.id, order.side, order.price, remaining);
        const std::optional<BookError> error = book_.add(rest);
        if (error.has_value()) {
            result.error = error;
            return result;
        }
        result.rested = true;
    }
    return result;
}

std::optional<BookError> MatchingEngine::cancel(OrderId id) {
    return book_.cancel(id);
}

SubmitResult MatchingEngine::modify(OrderId id, Price new_price, Quantity new_quantity) {
    SubmitResult result;
    const std::optional<RestingOrder> existing = book_.find(id);
    if (!existing.has_value()) {
        result.error = BookError::UnknownOrderId;
        return result;
    }
    if (new_quantity.value <= 0 || new_price.ticks <= 0) {
        result.error = BookError::InvalidOrder;
        return result;
    }

    const bool keeps_priority =
        new_price == existing->price && new_quantity.value <= existing->quantity.value;
    if (keeps_priority) {
        result.error = book_.modify(id, new_price, new_quantity);
        result.unfilled = Quantity{0};
        result.rested = true;
        return result;
    }

    const Side side = existing->side;
    const std::optional<BookError> cancelled = book_.cancel(id);
    if (cancelled.has_value()) {
        result.error = cancelled;
        return result;
    }
    return submit(Order::limit(id, side, new_price, new_quantity));
}

}  // namespace orderbook
