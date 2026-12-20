#include <gtest/gtest.h>

#include "naive_engine.hpp"
#include "workload.hpp"

namespace orderbook {
namespace {

// The benchmark baseline must implement the same matching rules as the real
// engine. Otherwise a throughput difference could come from different behaviour
// rather than from the data structure.
TEST(NaiveEngineTest, AgreesWithMatchingEngineOnAGeneratedWorkload) {
    const std::vector<Message> messages = bench::make_workload(1, 5000);
    MatchingEngine engine;
    bench::NaiveEngine naive;
    for (const Message& message : messages) {
        SubmitResult a;
        SubmitResult b;
        switch (message.type) {
            case MessageType::Add: {
                const Order order =
                    Order::limit(message.id, message.side, message.price, message.quantity);
                a = engine.submit(order);
                b = naive.submit(order);
                break;
            }
            case MessageType::Market: {
                const Order order = Order::market(message.id, message.side, message.quantity);
                a = engine.submit(order);
                b = naive.submit(order);
                break;
            }
            case MessageType::Cancel:
                EXPECT_EQ(engine.cancel(message.id), naive.cancel(message.id));
                break;
            case MessageType::Modify:
                a = engine.modify(message.id, message.price, message.quantity);
                b = naive.modify(message.id, message.price, message.quantity);
                break;
        }
        ASSERT_EQ(a.error, b.error);
        ASSERT_EQ(a.trades, b.trades);
    }
    EXPECT_EQ(engine.book().order_count(), naive.order_count());
}

}  // namespace
}  // namespace orderbook
