#pragma once

// A deliberately simple matching engine used only by tests.
//
// Resting orders sit in one vector. Finding the next order to fill is a linear
// scan: best price, and among equal prices the smallest arrival sequence. There
// is no map, no list, and no index. The scan is slow and easy to check by eye,
// which is the point: the real engine is compared against this model.

#include <algorithm>
#include <cstdint>
#include <optional>
#include <vector>

#include "orderbook/matching.hpp"
#include "orderbook/types.hpp"

namespace orderbook::testing {

class ReferenceEngine {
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
        if (find(order.id) != orders_.end()) {
            result.error = BookError::DuplicateOrderId;
            return result;
        }

        Quantity remaining = order.quantity;
        match(order, remaining, result.trades);
        result.unfilled = remaining;
        if (order.type == OrderType::Limit && remaining.value > 0) {
            orders_.push_back(
                Slot{RestingOrder{order.id, order.side, order.price, remaining}, next_sequence_++});
            result.rested = true;
        }
        return result;
    }

    std::optional<BookError> cancel(OrderId id) {
        const auto it = find(id);
        if (it == orders_.end()) {
            return BookError::UnknownOrderId;
        }
        orders_.erase(it);
        return std::nullopt;
    }

    SubmitResult modify(OrderId id, Price new_price, Quantity new_quantity) {
        SubmitResult result;
        const auto it = find(id);
        if (it == orders_.end()) {
            result.error = BookError::UnknownOrderId;
            return result;
        }
        if (new_quantity.value <= 0 || new_price.ticks <= 0) {
            result.error = BookError::InvalidOrder;
            return result;
        }
        const bool keeps_priority =
            new_price == it->order.price && new_quantity.value <= it->order.quantity.value;
        if (keeps_priority) {
            it->order.quantity = new_quantity;
            result.rested = true;
            return result;
        }
        const Side side = it->order.side;
        orders_.erase(it);
        return submit(Order::limit(id, side, new_price, new_quantity));
    }

    // Resting orders sorted by id, so two engines can be compared without
    // depending on container order.
    [[nodiscard]] std::vector<RestingOrder> resting_by_id() const {
        std::vector<RestingOrder> out;
        out.reserve(orders_.size());
        for (const Slot& slot : orders_) {
            out.push_back(slot.order);
        }
        std::sort(out.begin(), out.end(),
                  [](const RestingOrder& a, const RestingOrder& b) { return a.id < b.id; });
        return out;
    }

  private:
    struct Slot {
        RestingOrder order;
        std::uint64_t sequence{0};
    };

    std::vector<Slot> orders_;
    std::uint64_t next_sequence_{1};

    std::vector<Slot>::iterator find(OrderId id) {
        return std::find_if(orders_.begin(), orders_.end(),
                            [&](const Slot& slot) { return slot.order.id == id; });
    }

    // Index of the best resting order on `side`, or orders_.size() if none.
    // Buy side: highest price, then earliest sequence. Sell side: lowest price,
    // then earliest sequence.
    [[nodiscard]] std::size_t best_index(Side side) const {
        std::size_t best = orders_.size();
        for (std::size_t i = 0; i < orders_.size(); ++i) {
            if (orders_[i].order.side != side) {
                continue;
            }
            if (best == orders_.size()) {
                best = i;
                continue;
            }
            const RestingOrder& candidate = orders_[i].order;
            const RestingOrder& current = orders_[best].order;
            const bool better_price = side == Side::Buy ? candidate.price > current.price
                                                        : candidate.price < current.price;
            const bool same_price_earlier =
                candidate.price == current.price && orders_[i].sequence < orders_[best].sequence;
            if (better_price || same_price_earlier) {
                best = i;
            }
        }
        return best;
    }

    void match(const Order& aggressor, Quantity& remaining, std::vector<Trade>& trades) {
        const Side opposite_side = opposite(aggressor.side);
        while (remaining.value > 0) {
            const std::size_t index = best_index(opposite_side);
            if (index == orders_.size()) {
                break;
            }
            const RestingOrder& resting = orders_[index].order;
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
            orders_[index].order.quantity.value -= fill;
            if (orders_[index].order.quantity.value == 0) {
                orders_.erase(orders_.begin() + static_cast<std::ptrdiff_t>(index));
            }
        }
    }
};

// Canonical view of the real book's resting orders, sorted by id.
[[nodiscard]] inline std::vector<RestingOrder> resting_by_id(const OrderBook& book) {
    std::vector<RestingOrder> out = book.snapshot();
    std::sort(out.begin(), out.end(),
              [](const RestingOrder& a, const RestingOrder& b) { return a.id < b.id; });
    return out;
}

}  // namespace orderbook::testing
