#include "orderbook/book.hpp"

#include <gtest/gtest.h>

#include <optional>
#include <vector>

namespace orderbook {
namespace {

Order bid(std::uint64_t id, std::int64_t price, std::int64_t qty) {
    return Order::limit(OrderId{id}, Side::Buy, Price{price}, Quantity{qty});
}

Order ask(std::uint64_t id, std::int64_t price, std::int64_t qty) {
    return Order::limit(OrderId{id}, Side::Sell, Price{price}, Quantity{qty});
}

TEST(OrderBookTest, EmptyBookHasNoBestPrices) {
    const OrderBook book;
    EXPECT_EQ(book.best_bid(), std::nullopt);
    EXPECT_EQ(book.best_ask(), std::nullopt);
    EXPECT_EQ(book.order_count(), 0u);
}

TEST(OrderBookTest, AddSetsBestBidAndBestAsk) {
    OrderBook book;
    ASSERT_EQ(book.add(bid(1, 100, 10)), std::nullopt);
    ASSERT_EQ(book.add(ask(2, 105, 7)), std::nullopt);
    EXPECT_EQ(book.best_bid(), Price{100});
    EXPECT_EQ(book.best_ask(), Price{105});
    EXPECT_EQ(book.order_count(), 2u);
    EXPECT_TRUE(book.contains(OrderId{1}));
}

TEST(OrderBookTest, BestBidIsHighestAndBestAskIsLowest) {
    OrderBook book;
    ASSERT_EQ(book.add(bid(1, 100, 1)), std::nullopt);
    ASSERT_EQ(book.add(bid(2, 102, 1)), std::nullopt);
    ASSERT_EQ(book.add(bid(3, 101, 1)), std::nullopt);
    ASSERT_EQ(book.add(ask(4, 110, 1)), std::nullopt);
    ASSERT_EQ(book.add(ask(5, 108, 1)), std::nullopt);
    ASSERT_EQ(book.add(ask(6, 109, 1)), std::nullopt);
    EXPECT_EQ(book.best_bid(), Price{102});
    EXPECT_EQ(book.best_ask(), Price{108});
}

TEST(OrderBookTest, SamePriceKeepsArrivalOrder) {
    OrderBook book;
    ASSERT_EQ(book.add(bid(1, 100, 5)), std::nullopt);
    ASSERT_EQ(book.add(bid(2, 100, 6)), std::nullopt);
    ASSERT_EQ(book.add(bid(3, 100, 7)), std::nullopt);
    const std::vector<RestingOrder> queue = book.orders_at(Side::Buy, Price{100});
    ASSERT_EQ(queue.size(), 3u);
    EXPECT_EQ(queue[0].id, OrderId{1});
    EXPECT_EQ(queue[1].id, OrderId{2});
    EXPECT_EQ(queue[2].id, OrderId{3});
    EXPECT_EQ(book.quantity_at(Side::Buy, Price{100}), Quantity{18});
}

TEST(OrderBookTest, CancelRemovesOrderAndEmptyLevel) {
    OrderBook book;
    ASSERT_EQ(book.add(bid(1, 100, 5)), std::nullopt);
    ASSERT_EQ(book.add(bid(2, 99, 5)), std::nullopt);
    ASSERT_EQ(book.cancel(OrderId{1}), std::nullopt);
    EXPECT_FALSE(book.contains(OrderId{1}));
    EXPECT_EQ(book.best_bid(), Price{99});
    EXPECT_EQ(book.quantity_at(Side::Buy, Price{100}), Quantity{0});
    EXPECT_EQ(book.order_count(), 1u);
}

TEST(OrderBookTest, CancelFromMiddleKeepsOthersInOrder) {
    OrderBook book;
    ASSERT_EQ(book.add(ask(1, 100, 1)), std::nullopt);
    ASSERT_EQ(book.add(ask(2, 100, 1)), std::nullopt);
    ASSERT_EQ(book.add(ask(3, 100, 1)), std::nullopt);
    ASSERT_EQ(book.cancel(OrderId{2}), std::nullopt);
    const std::vector<RestingOrder> queue = book.orders_at(Side::Sell, Price{100});
    ASSERT_EQ(queue.size(), 2u);
    EXPECT_EQ(queue[0].id, OrderId{1});
    EXPECT_EQ(queue[1].id, OrderId{3});
}

TEST(OrderBookTest, ModifyDecreaseKeepsTimePriority) {
    OrderBook book;
    ASSERT_EQ(book.add(bid(1, 100, 10)), std::nullopt);
    ASSERT_EQ(book.add(bid(2, 100, 10)), std::nullopt);
    ASSERT_EQ(book.modify(OrderId{1}, Price{100}, Quantity{4}), std::nullopt);
    const std::vector<RestingOrder> queue = book.orders_at(Side::Buy, Price{100});
    ASSERT_EQ(queue.size(), 2u);
    EXPECT_EQ(queue[0].id, OrderId{1});
    EXPECT_EQ(queue[0].quantity, Quantity{4});
    EXPECT_EQ(queue[1].id, OrderId{2});
    EXPECT_EQ(book.quantity_at(Side::Buy, Price{100}), Quantity{14});
}

TEST(OrderBookTest, ModifyIncreaseLosesTimePriority) {
    OrderBook book;
    ASSERT_EQ(book.add(bid(1, 100, 10)), std::nullopt);
    ASSERT_EQ(book.add(bid(2, 100, 10)), std::nullopt);
    ASSERT_EQ(book.modify(OrderId{1}, Price{100}, Quantity{12}), std::nullopt);
    const std::vector<RestingOrder> queue = book.orders_at(Side::Buy, Price{100});
    ASSERT_EQ(queue.size(), 2u);
    EXPECT_EQ(queue[0].id, OrderId{2});
    EXPECT_EQ(queue[1].id, OrderId{1});
    EXPECT_EQ(queue[1].quantity, Quantity{12});
}

TEST(OrderBookTest, ModifyPriceMovesOrderAndLosesTimePriority) {
    OrderBook book;
    ASSERT_EQ(book.add(ask(1, 105, 8)), std::nullopt);
    ASSERT_EQ(book.add(ask(2, 106, 3)), std::nullopt);
    ASSERT_EQ(book.modify(OrderId{1}, Price{106}, Quantity{8}), std::nullopt);
    EXPECT_EQ(book.best_ask(), Price{106});
    EXPECT_TRUE(book.orders_at(Side::Sell, Price{105}).empty());
    const std::vector<RestingOrder> queue = book.orders_at(Side::Sell, Price{106});
    ASSERT_EQ(queue.size(), 2u);
    EXPECT_EQ(queue[0].id, OrderId{2});
    EXPECT_EQ(queue[1].id, OrderId{1});
    EXPECT_EQ(queue[1].price, Price{106});
}

TEST(OrderBookTest, ModifyToSamePriceAndSizeIsANoOp) {
    OrderBook book;
    ASSERT_EQ(book.add(bid(1, 100, 10)), std::nullopt);
    ASSERT_EQ(book.add(bid(2, 100, 10)), std::nullopt);
    ASSERT_EQ(book.modify(OrderId{1}, Price{100}, Quantity{10}), std::nullopt);
    const std::vector<RestingOrder> queue = book.orders_at(Side::Buy, Price{100});
    EXPECT_EQ(queue[0].id, OrderId{1});
    EXPECT_EQ(queue[1].id, OrderId{2});
}

TEST(OrderBookTest, RejectsInvalidDuplicateMarketAndUnknown) {
    OrderBook book;
    EXPECT_EQ(book.add(bid(1, 100, 0)), BookError::InvalidOrder);
    EXPECT_EQ(book.add(bid(1, 0, 5)), BookError::InvalidOrder);
    EXPECT_EQ(book.add(Order::market(OrderId{1}, Side::Buy, Quantity{5})), BookError::MarketOrder);
    ASSERT_EQ(book.add(bid(1, 100, 5)), std::nullopt);
    EXPECT_EQ(book.add(bid(1, 101, 5)), BookError::DuplicateOrderId);
    EXPECT_EQ(book.cancel(OrderId{99}), BookError::UnknownOrderId);
    EXPECT_EQ(book.modify(OrderId{99}, Price{100}, Quantity{1}), BookError::UnknownOrderId);
    EXPECT_EQ(book.modify(OrderId{1}, Price{100}, Quantity{0}), BookError::InvalidOrder);
    EXPECT_EQ(book.modify(OrderId{1}, Price{0}, Quantity{1}), BookError::InvalidOrder);
    // A rejected request leaves the book unchanged.
    EXPECT_EQ(book.order_count(), 1u);
    EXPECT_EQ(book.best_bid(), Price{100});
}

TEST(OrderBookTest, IdCanBeReusedAfterCancel) {
    OrderBook book;
    ASSERT_EQ(book.add(bid(1, 100, 5)), std::nullopt);
    ASSERT_EQ(book.cancel(OrderId{1}), std::nullopt);
    EXPECT_EQ(book.add(ask(1, 110, 2)), std::nullopt);
    EXPECT_EQ(book.best_ask(), Price{110});
    EXPECT_EQ(book.best_bid(), std::nullopt);
}

TEST(OrderBookTest, SnapshotListsBidsThenAsksInPriorityOrder) {
    OrderBook book;
    ASSERT_EQ(book.add(bid(1, 100, 1)), std::nullopt);
    ASSERT_EQ(book.add(bid(2, 101, 1)), std::nullopt);
    ASSERT_EQ(book.add(ask(3, 105, 1)), std::nullopt);
    ASSERT_EQ(book.add(ask(4, 104, 1)), std::nullopt);
    const std::vector<RestingOrder> snap = book.snapshot();
    ASSERT_EQ(snap.size(), 4u);
    EXPECT_EQ(snap[0].id, OrderId{2});
    EXPECT_EQ(snap[1].id, OrderId{1});
    EXPECT_EQ(snap[2].id, OrderId{4});
    EXPECT_EQ(snap[3].id, OrderId{3});
}

// M2 rests orders even when a bid is priced through the ask. Matching is M3.
TEST(OrderBookTest, CrossingOrdersRestWithoutMatching) {
    OrderBook book;
    ASSERT_EQ(book.add(ask(1, 100, 5)), std::nullopt);
    ASSERT_EQ(book.add(bid(2, 101, 5)), std::nullopt);
    EXPECT_EQ(book.best_bid(), Price{101});
    EXPECT_EQ(book.best_ask(), Price{100});
    EXPECT_EQ(book.order_count(), 2u);
}

}  // namespace
}  // namespace orderbook
