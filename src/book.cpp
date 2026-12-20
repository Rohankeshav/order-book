#include "orderbook/book.hpp"

#include <iterator>
#include <string_view>

namespace orderbook {

std::string_view to_string(BookError error) noexcept {
    switch (error) {
        case BookError::InvalidOrder:
            return "InvalidOrder";
        case BookError::MarketOrder:
            return "MarketOrder";
        case BookError::DuplicateOrderId:
            return "DuplicateOrderId";
        case BookError::UnknownOrderId:
            return "UnknownOrderId";
    }
    return "BookError(?)";
}

OrderBook::Level& OrderBook::level_for(Side side, Price price) {
    if (side == Side::Buy) {
        return bids_[price];
    }
    return asks_[price];
}

const OrderBook::Level* OrderBook::find_level(Side side, Price price) const {
    if (side == Side::Buy) {
        const auto it = bids_.find(price);
        return it == bids_.end() ? nullptr : &it->second;
    }
    const auto it = asks_.find(price);
    return it == asks_.end() ? nullptr : &it->second;
}

void OrderBook::erase_if_empty(Side side, Price price) {
    if (side == Side::Buy) {
        const auto it = bids_.find(price);
        if (it != bids_.end() && it->second.empty()) {
            bids_.erase(it);
        }
        return;
    }
    const auto it = asks_.find(price);
    if (it != asks_.end() && it->second.empty()) {
        asks_.erase(it);
    }
}

void OrderBook::rest(const RestingOrder& order) {
    Level& level = level_for(order.side, order.price);
    level.push_back(order);
    index_.emplace(order.id.value, Location{order.side, order.price, std::prev(level.end())});
}

std::optional<BookError> OrderBook::add(const Order& order) {
    if (order.type == OrderType::Market) {
        return BookError::MarketOrder;
    }
    if (validate(order).has_value()) {
        return BookError::InvalidOrder;
    }
    if (index_.contains(order.id.value)) {
        return BookError::DuplicateOrderId;
    }
    rest(RestingOrder{order.id, order.side, order.price, order.quantity});
    return std::nullopt;
}

std::optional<BookError> OrderBook::cancel(OrderId id) {
    const auto found = index_.find(id.value);
    if (found == index_.end()) {
        return BookError::UnknownOrderId;
    }
    const Location location = found->second;
    Level& level = level_for(location.side, location.price);
    level.erase(location.position);
    index_.erase(found);
    erase_if_empty(location.side, location.price);
    return std::nullopt;
}

std::optional<BookError> OrderBook::modify(OrderId id, Price new_price, Quantity new_quantity) {
    if (new_quantity.value <= 0 || new_price.ticks <= 0) {
        return BookError::InvalidOrder;
    }
    const auto found = index_.find(id.value);
    if (found == index_.end()) {
        return BookError::UnknownOrderId;
    }

    Location& location = found->second;
    RestingOrder& resting = *location.position;
    const bool price_changed = new_price != location.price;
    const bool size_increased = new_quantity > resting.quantity;

    if (!price_changed && !size_increased) {
        // Same price, same or smaller size: keep the place in the queue.
        resting.quantity = new_quantity;
        return std::nullopt;
    }

    // Price change or size increase: lose time priority. Copy the order, remove
    // it, then rest the updated copy at the back of the destination level.
    RestingOrder updated = resting;
    updated.price = new_price;
    updated.quantity = new_quantity;
    const Side side = location.side;
    const Price old_price = location.price;
    level_for(side, old_price).erase(location.position);
    index_.erase(found);
    erase_if_empty(side, old_price);
    rest(updated);
    return std::nullopt;
}

std::optional<Price> OrderBook::best_bid() const {
    if (bids_.empty()) {
        return std::nullopt;
    }
    return bids_.begin()->first;
}

std::optional<Price> OrderBook::best_ask() const {
    if (asks_.empty()) {
        return std::nullopt;
    }
    return asks_.begin()->first;
}

Quantity OrderBook::quantity_at(Side side, Price price) const {
    const Level* level = find_level(side, price);
    if (level == nullptr) {
        return Quantity{0};
    }
    std::int64_t total = 0;
    for (const RestingOrder& order : *level) {
        total += order.quantity.value;
    }
    return Quantity{total};
}

bool OrderBook::contains(OrderId id) const {
    return index_.contains(id.value);
}

std::vector<RestingOrder> OrderBook::snapshot() const {
    std::vector<RestingOrder> out;
    out.reserve(index_.size());
    for (const auto& [price, level] : bids_) {
        for (const RestingOrder& order : level) {
            out.push_back(order);
        }
    }
    for (const auto& [price, level] : asks_) {
        for (const RestingOrder& order : level) {
            out.push_back(order);
        }
    }
    return out;
}

std::optional<RestingOrder> OrderBook::find(OrderId id) const {
    const auto found = index_.find(id.value);
    if (found == index_.end()) {
        return std::nullopt;
    }
    return *found->second.position;
}

std::optional<RestingOrder> OrderBook::front(Side side) const {
    if (side == Side::Buy) {
        if (bids_.empty()) {
            return std::nullopt;
        }
        return bids_.begin()->second.front();
    }
    if (asks_.empty()) {
        return std::nullopt;
    }
    return asks_.begin()->second.front();
}

void OrderBook::fill_front(Side side, Quantity quantity) {
    // Callers are the matching engine, which only fills a positive amount up to
    // the resting size. A bad call is a bug in the engine, not a client error.
    const std::optional<RestingOrder> order = front(side);
    if (!order.has_value() || quantity.value <= 0 || quantity > order->quantity) {
        return;
    }
    Level& level = level_for(side, order->price);
    RestingOrder& resting = level.front();
    resting.quantity.value -= quantity.value;
    if (resting.quantity.value == 0) {
        index_.erase(resting.id.value);
        level.pop_front();
        erase_if_empty(side, order->price);
    }
}

std::vector<RestingOrder> OrderBook::orders_at(Side side, Price price) const {
    const Level* level = find_level(side, price);
    if (level == nullptr) {
        return {};
    }
    return {level->begin(), level->end()};
}

}  // namespace orderbook
