#include "orderbook/replay.hpp"

namespace orderbook {

ReplayResult replay(MatchingEngine& engine, const std::vector<Message>& messages) {
    ReplayResult result;
    for (const Message& message : messages) {
        switch (message.type) {
            case MessageType::Add: {
                const SubmitResult submitted = engine.submit(
                    Order::limit(message.id, message.side, message.price, message.quantity));
                if (!submitted.accepted()) {
                    ++result.rejected;
                    break;
                }
                result.trades.insert(result.trades.end(), submitted.trades.begin(),
                                     submitted.trades.end());
                ++result.applied;
                break;
            }
            case MessageType::Market: {
                const SubmitResult submitted =
                    engine.submit(Order::market(message.id, message.side, message.quantity));
                if (!submitted.accepted()) {
                    ++result.rejected;
                    break;
                }
                result.trades.insert(result.trades.end(), submitted.trades.begin(),
                                     submitted.trades.end());
                ++result.applied;
                break;
            }
            case MessageType::Cancel: {
                if (engine.cancel(message.id).has_value()) {
                    ++result.rejected;
                    break;
                }
                ++result.applied;
                break;
            }
            case MessageType::Modify: {
                const SubmitResult submitted =
                    engine.modify(message.id, message.price, message.quantity);
                if (!submitted.accepted()) {
                    ++result.rejected;
                    break;
                }
                result.trades.insert(result.trades.end(), submitted.trades.begin(),
                                     submitted.trades.end());
                ++result.applied;
                break;
            }
        }
    }
    return result;
}

}  // namespace orderbook
