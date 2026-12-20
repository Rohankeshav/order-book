#include <gtest/gtest.h>

#include <cstdint>
#include <random>
#include <string>
#include <vector>

#include "orderbook/replay.hpp"
#include "reference_engine.hpp"

namespace orderbook {
namespace {

// Applies the same random stream of operations to the real engine and to the
// reference model, and checks after every step that the trades and the resting
// orders agree. A fixed seed makes a failure reproducible.
void run_random_session(std::uint64_t seed, int steps) {
    MatchingEngine engine;
    testing::ReferenceEngine reference;
    std::mt19937_64 rng(seed);
    std::uniform_int_distribution<int> action(0, 9);
    std::uniform_int_distribution<int> side_dist(0, 1);
    std::uniform_int_distribution<int> price_dist(95, 105);
    std::uniform_int_distribution<int> qty_dist(1, 20);

    std::vector<OrderId> known_ids;
    std::uint64_t next_id = 1;

    for (int step = 0; step < steps; ++step) {
        const int roll = action(rng);
        const std::string where = "seed " + std::to_string(seed) + " step " + std::to_string(step);

        if (roll <= 5 || known_ids.empty()) {
            const Side side = side_dist(rng) == 0 ? Side::Buy : Side::Sell;
            const Order order = Order::limit(OrderId{next_id++}, side, Price{price_dist(rng)},
                                             Quantity{qty_dist(rng)});
            known_ids.push_back(order.id);
            const SubmitResult a = engine.submit(order);
            const SubmitResult b = reference.submit(order);
            EXPECT_EQ(a.error, b.error) << where;
            EXPECT_EQ(a.trades, b.trades) << where;
            EXPECT_EQ(a.unfilled, b.unfilled) << where;
            EXPECT_EQ(a.rested, b.rested) << where;
        } else if (roll == 6) {
            const Side side = side_dist(rng) == 0 ? Side::Buy : Side::Sell;
            const Order order = Order::market(OrderId{next_id++}, side, Quantity{qty_dist(rng)});
            const SubmitResult a = engine.submit(order);
            const SubmitResult b = reference.submit(order);
            EXPECT_EQ(a.error, b.error) << where;
            EXPECT_EQ(a.trades, b.trades) << where;
            EXPECT_EQ(a.unfilled, b.unfilled) << where;
            EXPECT_EQ(a.rested, b.rested) << where;
        } else if (roll == 7) {
            std::uniform_int_distribution<std::size_t> pick(0, known_ids.size() - 1);
            const OrderId id = known_ids[pick(rng)];
            EXPECT_EQ(engine.cancel(id), reference.cancel(id)) << where;
        } else if (roll == 8) {
            std::uniform_int_distribution<std::size_t> pick(0, known_ids.size() - 1);
            const OrderId id = known_ids[pick(rng)];
            const Price price{price_dist(rng)};
            const Quantity quantity{qty_dist(rng)};
            const SubmitResult a = engine.modify(id, price, quantity);
            const SubmitResult b = reference.modify(id, price, quantity);
            EXPECT_EQ(a.error, b.error) << where;
            EXPECT_EQ(a.trades, b.trades) << where;
            EXPECT_EQ(a.rested, b.rested) << where;
        } else {
            // Reuse a fresh id that was never submitted, and also retry an id
            // that may still be resting, so duplicate rejection is compared too.
            const Order order = Order::limit(OrderId{next_id == 1 ? 1 : next_id - 1}, Side::Buy,
                                             Price{100}, Quantity{1});
            const SubmitResult a = engine.submit(order);
            const SubmitResult b = reference.submit(order);
            EXPECT_EQ(a.error, b.error) << where;
            EXPECT_EQ(a.trades, b.trades) << where;
        }

        EXPECT_EQ(testing::resting_by_id(engine.book()), reference.resting_by_id()) << where;
        if (::testing::Test::HasFailure()) {
            return;
        }
    }
}

TEST(PropertyTest, RandomSessionsMatchTheReferenceModel) {
    for (const std::uint64_t seed : {1ULL, 2ULL, 3ULL, 7ULL, 99ULL}) {
        run_random_session(seed, 2000);
    }
}

TEST(PropertyTest, ReferenceAndEngineAgreeOnTheSampleReplay) {
    std::string error;
    const std::vector<Message> messages = load_messages(OB_SAMPLE_PATH, error);
    ASSERT_TRUE(error.empty()) << error;

    MatchingEngine engine;
    testing::ReferenceEngine reference;
    for (const Message& message : messages) {
        switch (message.type) {
            case MessageType::Add: {
                const Order order =
                    Order::limit(message.id, message.side, message.price, message.quantity);
                EXPECT_EQ(engine.submit(order).trades, reference.submit(order).trades);
                break;
            }
            case MessageType::Market: {
                const Order order = Order::market(message.id, message.side, message.quantity);
                EXPECT_EQ(engine.submit(order).trades, reference.submit(order).trades);
                break;
            }
            case MessageType::Cancel:
                EXPECT_EQ(engine.cancel(message.id), reference.cancel(message.id));
                break;
            case MessageType::Modify: {
                const SubmitResult a = engine.modify(message.id, message.price, message.quantity);
                const SubmitResult b =
                    reference.modify(message.id, message.price, message.quantity);
                EXPECT_EQ(a.error, b.error);
                EXPECT_EQ(a.trades, b.trades);
                break;
            }
        }
        EXPECT_EQ(testing::resting_by_id(engine.book()), reference.resting_by_id());
    }
}

}  // namespace
}  // namespace orderbook
