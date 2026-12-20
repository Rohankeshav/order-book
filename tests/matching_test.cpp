#include "orderbook/matching.hpp"

#include <gtest/gtest.h>

#include <vector>

namespace orderbook {
namespace {

Order bid(std::uint64_t id, std::int64_t price, std::int64_t qty) {
    return Order::limit(OrderId{id}, Side::Buy, Price{price}, Quantity{qty});
}

Order ask(std::uint64_t id, std::int64_t price, std::int64_t qty) {
    return Order::limit(OrderId{id}, Side::Sell, Price{price}, Quantity{qty});
}

TEST(MatchingTest, NonCrossingLimitRestsWithNoTrades) {
    MatchingEngine engine;
    const SubmitResult result = engine.submit(bid(1, 100, 10));
    ASSERT_TRUE(result.accepted());
    EXPECT_TRUE(result.trades.empty());
    EXPECT_TRUE(result.rested);
    EXPECT_EQ(result.unfilled, Quantity{10});
    EXPECT_EQ(engine.book().best_bid(), Price{100});
}

TEST(MatchingTest, FullFillRemovesRestingOrder) {
    MatchingEngine engine;
    ASSERT_TRUE(engine.submit(ask(1, 100, 10)).accepted());
    const SubmitResult result = engine.submit(bid(2, 100, 10));
    ASSERT_TRUE(result.accepted());
    ASSERT_EQ(result.trades.size(), 1u);
    EXPECT_EQ(result.trades[0],
              (Trade{OrderId{2}, OrderId{1}, Price{100}, Quantity{10}, Side::Buy}));
    EXPECT_FALSE(result.rested);
    EXPECT_EQ(result.unfilled, Quantity{0});
    EXPECT_EQ(engine.book().order_count(), 0u);
    EXPECT_EQ(engine.book().best_ask(), std::nullopt);
}

TEST(MatchingTest, PartialFillLeavesRestingRemainder) {
    MatchingEngine engine;
    ASSERT_TRUE(engine.submit(ask(1, 100, 10)).accepted());
    const SubmitResult result = engine.submit(bid(2, 100, 4));
    ASSERT_EQ(result.trades.size(), 1u);
    EXPECT_EQ(result.trades[0].quantity, Quantity{4});
    EXPECT_FALSE(result.rested);
    const std::optional<RestingOrder> left = engine.book().find(OrderId{1});
    ASSERT_TRUE(left.has_value());
    EXPECT_EQ(left->quantity, Quantity{6});
}

TEST(MatchingTest, IncomingRemainderRestsAfterPartialTake) {
    MatchingEngine engine;
    ASSERT_TRUE(engine.submit(ask(1, 100, 4)).accepted());
    const SubmitResult result = engine.submit(bid(2, 101, 10));
    ASSERT_EQ(result.trades.size(), 1u);
    EXPECT_EQ(result.trades[0].price, Price{100});  // resting price, not the limit
    EXPECT_TRUE(result.rested);
    EXPECT_EQ(result.unfilled, Quantity{6});
    EXPECT_EQ(engine.book().best_bid(), Price{101});
    EXPECT_EQ(engine.book().quantity_at(Side::Buy, Price{101}), Quantity{6});
    EXPECT_EQ(engine.book().best_ask(), std::nullopt);
}

TEST(MatchingTest, TradesWalkPriceThenTimeAndAreEmittedInOrder) {
    MatchingEngine engine;
    ASSERT_TRUE(engine.submit(ask(1, 101, 5)).accepted());
    ASSERT_TRUE(engine.submit(ask(2, 100, 5)).accepted());
    ASSERT_TRUE(engine.submit(ask(3, 100, 5)).accepted());
    // Buy 12 at 101: takes the cheaper ask first, and at 100 the older order first.
    const SubmitResult result = engine.submit(bid(4, 101, 12));
    ASSERT_EQ(result.trades.size(), 3u);
    EXPECT_EQ(result.trades[0].resting_id, OrderId{2});
    EXPECT_EQ(result.trades[0].price, Price{100});
    EXPECT_EQ(result.trades[0].quantity, Quantity{5});
    EXPECT_EQ(result.trades[1].resting_id, OrderId{3});
    EXPECT_EQ(result.trades[1].quantity, Quantity{5});
    EXPECT_EQ(result.trades[2].resting_id, OrderId{1});
    EXPECT_EQ(result.trades[2].price, Price{101});
    EXPECT_EQ(result.trades[2].quantity, Quantity{2});
    EXPECT_EQ(engine.book().find(OrderId{1})->quantity, Quantity{3});
    EXPECT_FALSE(result.rested);
}

TEST(MatchingTest, LimitStopsWhenPriceDoesNotCross) {
    MatchingEngine engine;
    ASSERT_TRUE(engine.submit(ask(1, 105, 5)).accepted());
    const SubmitResult result = engine.submit(bid(2, 104, 5));
    EXPECT_TRUE(result.trades.empty());
    EXPECT_TRUE(result.rested);
    EXPECT_EQ(engine.book().best_bid(), Price{104});
    EXPECT_EQ(engine.book().best_ask(), Price{105});
}

TEST(MatchingTest, MarketOrderFillsAndDoesNotRest) {
    MatchingEngine engine;
    ASSERT_TRUE(engine.submit(ask(1, 100, 3)).accepted());
    ASSERT_TRUE(engine.submit(ask(2, 102, 3)).accepted());
    const SubmitResult result = engine.submit(Order::market(OrderId{3}, Side::Buy, Quantity{10}));
    ASSERT_TRUE(result.accepted());
    ASSERT_EQ(result.trades.size(), 2u);
    EXPECT_EQ(result.unfilled, Quantity{4});
    EXPECT_FALSE(result.rested);
    EXPECT_EQ(engine.book().order_count(), 0u);
    EXPECT_FALSE(engine.book().contains(OrderId{3}));
}

TEST(MatchingTest, MarketOrderOnEmptyBookTradesNothing) {
    MatchingEngine engine;
    const SubmitResult result = engine.submit(Order::market(OrderId{1}, Side::Sell, Quantity{5}));
    ASSERT_TRUE(result.accepted());
    EXPECT_TRUE(result.trades.empty());
    EXPECT_EQ(result.unfilled, Quantity{5});
    EXPECT_EQ(engine.book().order_count(), 0u);
}

TEST(MatchingTest, SellAggressorMatchesBestBid) {
    MatchingEngine engine;
    ASSERT_TRUE(engine.submit(bid(1, 100, 5)).accepted());
    ASSERT_TRUE(engine.submit(bid(2, 102, 5)).accepted());
    const SubmitResult result = engine.submit(ask(3, 100, 5));
    ASSERT_EQ(result.trades.size(), 1u);
    EXPECT_EQ(result.trades[0].resting_id, OrderId{2});
    EXPECT_EQ(result.trades[0].price, Price{102});
    EXPECT_EQ(result.trades[0].aggressor_side, Side::Sell);
}

TEST(MatchingTest, RejectsInvalidAndDuplicateWithoutTrading) {
    MatchingEngine engine;
    ASSERT_TRUE(engine.submit(bid(1, 100, 5)).accepted());
    const SubmitResult dup = engine.submit(ask(1, 90, 5));
    EXPECT_EQ(dup.error, BookError::DuplicateOrderId);
    EXPECT_TRUE(dup.trades.empty());
    EXPECT_EQ(engine.book().best_bid(), Price{100});

    const SubmitResult bad = engine.submit(bid(2, 0, 5));
    EXPECT_EQ(bad.error, BookError::InvalidOrder);
    const SubmitResult bad_market =
        engine.submit(Order::market(OrderId{3}, Side::Buy, Quantity{0}));
    EXPECT_EQ(bad_market.error, BookError::InvalidOrder);
}

TEST(MatchingTest, ModifyDecreaseKeepsPriorityAndDoesNotTrade) {
    MatchingEngine engine;
    ASSERT_TRUE(engine.submit(bid(1, 100, 10)).accepted());
    ASSERT_TRUE(engine.submit(bid(2, 100, 10)).accepted());
    const SubmitResult result = engine.modify(OrderId{1}, Price{100}, Quantity{4});
    ASSERT_TRUE(result.accepted());
    EXPECT_TRUE(result.trades.empty());
    const std::vector<RestingOrder> queue = engine.book().orders_at(Side::Buy, Price{100});
    ASSERT_EQ(queue.size(), 2u);
    EXPECT_EQ(queue[0].id, OrderId{1});
    EXPECT_EQ(queue[0].quantity, Quantity{4});
}

TEST(MatchingTest, ModifyThatCrossesMatches) {
    MatchingEngine engine;
    ASSERT_TRUE(engine.submit(ask(1, 100, 5)).accepted());
    ASSERT_TRUE(engine.submit(bid(2, 99, 5)).accepted());
    const SubmitResult result = engine.modify(OrderId{2}, Price{100}, Quantity{5});
    ASSERT_TRUE(result.accepted());
    ASSERT_EQ(result.trades.size(), 1u);
    EXPECT_EQ(result.trades[0].resting_id, OrderId{1});
    EXPECT_EQ(engine.book().order_count(), 0u);
}

TEST(MatchingTest, CancelGoesThroughTheEngine) {
    MatchingEngine engine;
    ASSERT_TRUE(engine.submit(bid(1, 100, 5)).accepted());
    EXPECT_EQ(engine.cancel(OrderId{1}), std::nullopt);
    EXPECT_EQ(engine.book().order_count(), 0u);
    EXPECT_EQ(engine.cancel(OrderId{1}), BookError::UnknownOrderId);
}

}  // namespace
}  // namespace orderbook
