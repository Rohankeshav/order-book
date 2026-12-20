#pragma once

#include <cstddef>
#include <vector>

#include "orderbook/matching.hpp"
#include "orderbook/message.hpp"

namespace orderbook {

struct ReplayResult {
    std::vector<Trade> trades;
    std::size_t applied{0};   // messages the engine accepted
    std::size_t rejected{0};  // messages the engine refused; replay continues
};

// Drives `engine` with `messages` in file order. A message the engine rejects
// (duplicate id, unknown cancel, invalid size) increments `rejected` and does
// not stop the replay: a recorded file can contain a cancel for an order that
// already filled, and the rest of the file is still meaningful.
[[nodiscard]] ReplayResult replay(MatchingEngine& engine, const std::vector<Message>& messages);

}  // namespace orderbook
