#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "orderbook/types.hpp"

namespace orderbook {

enum class MessageType : std::uint8_t {
    Add,     // A: rest or match a limit order
    Cancel,  // C: remove a resting order
    Modify,  // M: change price and/or quantity
    Market,  // K: market order
};

// One line of a message file, already parsed into the engine's types.
struct Message {
    MessageType type{MessageType::Add};
    OrderId id;
    Side side{Side::Buy};
    Price price;
    Quantity quantity;

    friend constexpr bool operator==(const Message&, const Message&) = default;
};

// Parses one message file. Blank lines and lines whose first non-space
// character is '#' are ignored.
//
// Grammar, fields separated by spaces:
//   A <id> <B|S> <price_ticks> <quantity>
//   C <id>
//   M <id> <price_ticks> <quantity>
//   K <id> <B|S> <quantity>
//
// Prices are integer ticks, never decimals, so the file cannot smuggle in a
// floating-point price. On failure, `error` is set to a message that names the
// line, and the returned vector is empty.
[[nodiscard]] std::vector<Message> parse_messages(std::string_view text, std::string& error);

// Reads a file and parses it. On failure, `error` describes the problem.
[[nodiscard]] std::vector<Message> load_messages(const std::string& path, std::string& error);

[[nodiscard]] std::string_view to_string(MessageType type) noexcept;

}  // namespace orderbook
