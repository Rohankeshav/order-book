// Replays a message file through the matching engine and prints every trade.
//
// Usage: orderbook_replay <message-file>

#include <iostream>
#include <string>

#include "orderbook/replay.hpp"

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "usage: orderbook_replay <message-file>\n";
        return 1;
    }

    std::string error;
    const std::vector<orderbook::Message> messages = orderbook::load_messages(argv[1], error);
    if (!error.empty()) {
        std::cerr << error << '\n';
        return 1;
    }

    orderbook::MatchingEngine engine;
    const orderbook::ReplayResult result = orderbook::replay(engine, messages);
    for (const orderbook::Trade& trade : result.trades) {
        std::cout << trade << '\n';
    }
    std::cout << "messages " << messages.size() << ", applied " << result.applied << ", rejected "
              << result.rejected << ", trades " << result.trades.size() << '\n';
    return 0;
}
