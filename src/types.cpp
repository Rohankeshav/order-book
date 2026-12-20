#include "orderbook/types.hpp"

#include <ostream>

namespace orderbook {

std::string_view to_string(Side side) noexcept {
    switch (side) {
        case Side::Buy:
            return "Buy";
        case Side::Sell:
            return "Sell";
    }
    return "Side(?)";
}

std::string_view to_string(OrderType type) noexcept {
    switch (type) {
        case OrderType::Limit:
            return "Limit";
        case OrderType::Market:
            return "Market";
    }
    return "OrderType(?)";
}

std::string_view to_string(OrderError error) noexcept {
    switch (error) {
        case OrderError::NonPositiveQuantity:
            return "NonPositiveQuantity";
        case OrderError::NonPositiveLimitPrice:
            return "NonPositiveLimitPrice";
        case OrderError::MarketOrderHasPrice:
            return "MarketOrderHasPrice";
    }
    return "OrderError(?)";
}

std::ostream& operator<<(std::ostream& os, OrderId id) {
    return os << "OrderId{" << id.value << "}";
}

std::ostream& operator<<(std::ostream& os, Quantity quantity) {
    return os << "Quantity{" << quantity.value << "}";
}

std::ostream& operator<<(std::ostream& os, Side side) {
    return os << to_string(side);
}

std::ostream& operator<<(std::ostream& os, OrderType type) {
    return os << to_string(type);
}

std::ostream& operator<<(std::ostream& os, OrderError error) {
    return os << to_string(error);
}

std::ostream& operator<<(std::ostream& os, const Order& order) {
    return os << "Order{" << order.id << ", " << order.side << ", " << order.type << ", "
              << order.price << ", " << order.quantity << "}";
}

std::ostream& operator<<(std::ostream& os, const Trade& trade) {
    return os << "Trade{aggressor=" << trade.aggressor_id << " (" << trade.aggressor_side
              << "), resting=" << trade.resting_id << ", " << trade.price << ", " << trade.quantity
              << "}";
}

}  // namespace orderbook
