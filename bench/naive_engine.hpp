#pragma once

// Naive book used only as a benchmark baseline.
//
// Each side is a std::map from price to a std::vector of orders. The vector
// keeps arrival order. Cancel and the id lookup scan every resting order.
// There is no hash index. Matching uses the same price-time rules as
// MatchingEngine, so the throughput comparison is about the data structure,
// not about different matching rules.

#include <cstdint>
#include <map>
#include <optional>
#include <vector>

#include "orderbook/matching.hpp"
#include "orderbook/types.hpp"

namespace orderbook::bench {

class NaiveEngine {
  public:
    SubmitResult submit(const Order& order) {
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
        if (contains(order.id)) {
            result.error = BookError::DuplicateOrderId;
            return result;
        }

        Quantity remaining = order.quantity;
        match(order, remaining, result.trades);
        result.unfilled = remaining;
        if (order.type == OrderType::Limit && remaining.value > 0) {
            level(order.side, order.price)
                .push_back(RestingOrder{order.id, order.side, order.price, remaining});
            result.rested = true;
        }
        return result;
    }

    std::optional<BookError> cancel(OrderId id) {
        if (erase(bids_, id) || erase(asks_, id)) {
            return std::nullopt;
        }
        return BookError::UnknownOrderId;
    }

    SubmitResult modify(OrderId id, Price new_price, Quantity new_quantity) {
        SubmitResult result;
        RestingOrder* existing = find(id);
        if (existing == nullptr) {
            result.error = BookError::UnknownOrderId;
            return result;
        }
        if (new_quantity.value <= 0 || new_price.ticks <= 0) {
            result.error = BookError::InvalidOrder;
            return result;
        }
        if (new_price == existing->price && new_quantity.value <= existing->quantity.value) {
            existing->quantity = new_quantity;
            result.rested = true;
            return result;
        }
        const Side side = existing->side;
        cancel(id);
        return submit(Order::limit(id, side, new_price, new_quantity));
    }

    [[nodiscard]] std::size_t order_count() const {
        std::size_t n = 0;
        for (const auto& [price, orders] : bids_) {
            n += orders.size();
        }
        for (const auto& [price, orders] : asks_) {
            n += orders.size();
        }
        return n;
    }

  private:
    using Level = std::vector<RestingOrder>;

    std::map<Price, Level, std::greater<Price>> bids_;
    std::map<Price, Level> asks_;

    Level& level(Side side, Price price) { return side == Side::Buy ? bids_[price] : asks_[price]; }

    bool contains(OrderId id) const { return find_const(id) != nullptr; }

    const RestingOrder* find_const(OrderId id) const {
        for (const auto& [price, orders] : bids_) {
            for (const RestingOrder& order : orders) {
                if (order.id == id) {
                    return &order;
                }
            }
        }
        for (const auto& [price, orders] : asks_) {
            for (const RestingOrder& order : orders) {
                if (order.id == id) {
                    return &order;
                }
            }
        }
        return nullptr;
    }

    RestingOrder* find(OrderId id) { return const_cast<RestingOrder*>(find_const(id)); }

    template <typename Map>
    bool erase(Map& levels, OrderId id) {
        for (auto level_it = levels.begin(); level_it != levels.end(); ++level_it) {
            Level& orders = level_it->second;
            for (auto it = orders.begin(); it != orders.end(); ++it) {
                if (it->id == id) {
                    orders.erase(it);
                    if (orders.empty()) {
                        levels.erase(level_it);
                    }
                    return true;
                }
            }
        }
        return false;
    }

    void match(const Order& aggressor, Quantity& remaining, std::vector<Trade>& trades) {
        while (remaining.value > 0) {
            Level* best = best_level(opposite(aggressor.side));
            if (best == nullptr || best->empty()) {
                break;
            }
            RestingOrder& resting = best->front();
            const bool crosses = aggressor.type == OrderType::Market ||
                                 (aggressor.side == Side::Buy ? aggressor.price >= resting.price
                                                              : aggressor.price <= resting.price);
            if (!crosses) {
                break;
            }
            const std::int64_t fill =
                remaining.value < resting.quantity.value ? remaining.value : resting.quantity.value;
            trades.push_back(
                Trade{aggressor.id, resting.id, resting.price, Quantity{fill}, aggressor.side});
            remaining.value -= fill;
            resting.quantity.value -= fill;
            if (resting.quantity.value == 0) {
                best->erase(best->begin());
                drop_empty(opposite(aggressor.side));
            }
        }
    }

    Level* best_level(Side side) {
        if (side == Side::Buy) {
            return bids_.empty() ? nullptr : &bids_.begin()->second;
        }
        return asks_.empty() ? nullptr : &asks_.begin()->second;
    }

    void drop_empty(Side side) {
        if (side == Side::Buy) {
            if (!bids_.empty() && bids_.begin()->second.empty()) {
                bids_.erase(bids_.begin());
            }
            return;
        }
        if (!asks_.empty() && asks_.begin()->second.empty()) {
            asks_.erase(asks_.begin());
        }
    }
};

}  // namespace orderbook::bench
