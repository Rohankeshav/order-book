#include "orderbook/types.hpp"

#include <gtest/gtest.h>

#include <optional>
#include <sstream>
#include <string>
#include <type_traits>

namespace orderbook {
namespace {

// The core types are plain values: copied with memcpy, no hidden heap
// allocation, and no surprise size growth. These checks run at compile time.
static_assert(std::is_trivially_copyable_v<Price>);
static_assert(std::is_trivially_copyable_v<OrderId>);
static_assert(std::is_trivially_copyable_v<Quantity>);
static_assert(std::is_trivially_copyable_v<Order>);
static_assert(std::is_trivially_copyable_v<Trade>);
static_assert(sizeof(Price) == sizeof(std::int64_t));
static_assert(sizeof(OrderId) == sizeof(std::uint64_t));
static_assert(sizeof(Quantity) == sizeof(std::int64_t));
static_assert(sizeof(Side) == 1);
static_assert(sizeof(OrderType) == 1);
static_assert(sizeof(Order) <= 32, "Order should stay within half a cache line");

// The strong types must not convert from raw integers implicitly, otherwise
// they wouldn't stop mixed-up arguments.
static_assert(!std::is_convertible_v<std::int64_t, Price>);
static_assert(!std::is_convertible_v<std::int64_t, Quantity>);
static_assert(!std::is_convertible_v<std::uint64_t, OrderId>);
static_assert(!std::is_convertible_v<Price, Quantity>);
static_assert(!std::is_convertible_v<Quantity, Price>);

// validate() and the factories are constexpr, so they can be checked at
// compile time too.
static_assert(!validate(Order::limit(OrderId{1}, Side::Buy, Price{100}, Quantity{10})));
static_assert(opposite(Side::Buy) == Side::Sell);

template <typename T>
std::string to_text(const T& value) {
    std::ostringstream out;
    out << value;
    return out.str();
}

TEST(SideTest, OppositeFlipsSide) {
    EXPECT_EQ(opposite(Side::Buy), Side::Sell);
    EXPECT_EQ(opposite(Side::Sell), Side::Buy);
    EXPECT_EQ(opposite(opposite(Side::Buy)), Side::Buy);
}

TEST(StrongTypesTest, CompareByUnderlyingValue) {
    EXPECT_LT(OrderId{1}, OrderId{2});
    EXPECT_EQ(OrderId{7}, OrderId{7});
    EXPECT_LT(Quantity{5}, Quantity{10});
    EXPECT_EQ(Quantity{}, Quantity{0});
}

TEST(OrderTest, LimitFactorySetsEveryField) {
    const Order order = Order::limit(OrderId{1}, Side::Sell, Price{10125}, Quantity{300});
    EXPECT_EQ(order.id, OrderId{1});
    EXPECT_EQ(order.side, Side::Sell);
    EXPECT_EQ(order.type, OrderType::Limit);
    EXPECT_EQ(order.price, Price{10125});
    EXPECT_EQ(order.quantity, Quantity{300});
}

TEST(OrderTest, MarketFactoryUsesZeroPrice) {
    const Order order = Order::market(OrderId{2}, Side::Buy, Quantity{50});
    EXPECT_EQ(order.type, OrderType::Market);
    EXPECT_EQ(order.price, Price{0});
    EXPECT_EQ(order.quantity, Quantity{50});
}

TEST(OrderTest, EqualityComparesAllFields) {
    const Order a = Order::limit(OrderId{1}, Side::Buy, Price{100}, Quantity{10});
    EXPECT_EQ(a, Order::limit(OrderId{1}, Side::Buy, Price{100}, Quantity{10}));
    EXPECT_NE(a, Order::limit(OrderId{2}, Side::Buy, Price{100}, Quantity{10}));
    EXPECT_NE(a, Order::limit(OrderId{1}, Side::Sell, Price{100}, Quantity{10}));
    EXPECT_NE(a, Order::limit(OrderId{1}, Side::Buy, Price{101}, Quantity{10}));
    EXPECT_NE(a, Order::limit(OrderId{1}, Side::Buy, Price{100}, Quantity{11}));
}

TEST(ValidateTest, AcceptsWellFormedOrders) {
    EXPECT_EQ(validate(Order::limit(OrderId{1}, Side::Buy, Price{1}, Quantity{1})), std::nullopt);
    EXPECT_EQ(validate(Order::market(OrderId{2}, Side::Sell, Quantity{1})), std::nullopt);
}

TEST(ValidateTest, RejectsNonPositiveQuantity) {
    EXPECT_EQ(validate(Order::limit(OrderId{1}, Side::Buy, Price{100}, Quantity{0})),
              OrderError::NonPositiveQuantity);
    EXPECT_EQ(validate(Order::limit(OrderId{1}, Side::Buy, Price{100}, Quantity{-5})),
              OrderError::NonPositiveQuantity);
    EXPECT_EQ(validate(Order::market(OrderId{1}, Side::Sell, Quantity{0})),
              OrderError::NonPositiveQuantity);
}

TEST(ValidateTest, RejectsNonPositiveLimitPrice) {
    EXPECT_EQ(validate(Order::limit(OrderId{1}, Side::Buy, Price{0}, Quantity{10})),
              OrderError::NonPositiveLimitPrice);
    EXPECT_EQ(validate(Order::limit(OrderId{1}, Side::Sell, Price{-100}, Quantity{10})),
              OrderError::NonPositiveLimitPrice);
}

TEST(ValidateTest, RejectsMarketOrderWithPrice) {
    Order order = Order::market(OrderId{1}, Side::Buy, Quantity{10});
    order.price = Price{100};
    EXPECT_EQ(validate(order), OrderError::MarketOrderHasPrice);
}

TEST(TradeTest, EqualityComparesAllFields) {
    const Trade trade{OrderId{9}, OrderId{3}, Price{10125}, Quantity{100}, Side::Buy};
    Trade other = trade;
    EXPECT_EQ(trade, other);
    other.aggressor_side = Side::Sell;
    EXPECT_NE(trade, other);
}

TEST(PrintingTest, ProducesReadableText) {
    EXPECT_EQ(to_text(Side::Buy), "Buy");
    EXPECT_EQ(to_text(OrderType::Market), "Market");
    EXPECT_EQ(to_text(OrderError::MarketOrderHasPrice), "MarketOrderHasPrice");
    EXPECT_EQ(to_text(Order::limit(OrderId{1}, Side::Sell, Price{10125}, Quantity{300})),
              "Order{OrderId{1}, Sell, Limit, Price{10125 ticks}, Quantity{300}}");
    EXPECT_EQ(to_text(Trade{OrderId{9}, OrderId{3}, Price{10125}, Quantity{100}, Side::Buy}),
              "Trade{aggressor=OrderId{9} (Buy), resting=OrderId{3}, Price{10125 ticks}, "
              "Quantity{100}}");
}

}  // namespace
}  // namespace orderbook
