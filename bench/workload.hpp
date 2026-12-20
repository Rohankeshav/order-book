#pragma once

// Builds a deterministic message workload for the benchmarks. The messages are
// generated in memory with the same rules as tools/generate_main.cpp: mostly
// adds, with some markets, cancels and modifies. Prices are ticks.

#include <cstdint>
#include <optional>
#include <random>
#include <vector>

#include "orderbook/message.hpp"

namespace orderbook::bench {

inline std::vector<Message> make_workload(std::uint64_t seed, int count) {
    std::mt19937_64 rng(seed);
    std::uniform_int_distribution<int> action(0, 9);
    std::uniform_int_distribution<int> side_dist(0, 1);
    std::uniform_int_distribution<int> price_dist(9900, 10100);
    std::uniform_int_distribution<int> qty_dist(1, 50);

    std::vector<Message> messages;
    messages.reserve(static_cast<std::size_t>(count));
    std::vector<std::uint64_t> live;
    std::uint64_t next_id = 1;
    for (int i = 0; i < count; ++i) {
        const int roll = action(rng);
        Message message;
        if (roll <= 6 || live.empty()) {
            message.type = MessageType::Add;
            message.id = OrderId{next_id++};
            message.side = side_dist(rng) == 0 ? Side::Buy : Side::Sell;
            message.price = Price{price_dist(rng)};
            message.quantity = Quantity{qty_dist(rng)};
            live.push_back(message.id.value);
        } else if (roll == 7) {
            message.type = MessageType::Market;
            message.id = OrderId{next_id++};
            message.side = side_dist(rng) == 0 ? Side::Buy : Side::Sell;
            message.quantity = Quantity{qty_dist(rng)};
        } else if (roll == 8) {
            std::uniform_int_distribution<std::size_t> pick(0, live.size() - 1);
            const std::size_t index = pick(rng);
            message.type = MessageType::Cancel;
            message.id = OrderId{live[index]};
            live[index] = live.back();
            live.pop_back();
        } else {
            std::uniform_int_distribution<std::size_t> pick(0, live.size() - 1);
            message.type = MessageType::Modify;
            message.id = OrderId{live[pick(rng)]};
            message.price = Price{price_dist(rng)};
            message.quantity = Quantity{qty_dist(rng)};
        }
        messages.push_back(message);
    }
    return messages;
}

template <typename Engine>
void apply(Engine& engine, const Message& message) {
    switch (message.type) {
        case MessageType::Add: {
            const SubmitResult result = engine.submit(
                Order::limit(message.id, message.side, message.price, message.quantity));
            (void)result;
            break;
        }
        case MessageType::Market: {
            const SubmitResult result =
                engine.submit(Order::market(message.id, message.side, message.quantity));
            (void)result;
            break;
        }
        case MessageType::Cancel: {
            const std::optional<BookError> error = engine.cancel(message.id);
            (void)error;
            break;
        }
        case MessageType::Modify: {
            const SubmitResult result = engine.modify(message.id, message.price, message.quantity);
            (void)result;
            break;
        }
    }
}

}  // namespace orderbook::bench
