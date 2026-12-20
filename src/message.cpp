#include "orderbook/message.hpp"

#include <charconv>
#include <fstream>
#include <sstream>

namespace orderbook {

std::string_view to_string(MessageType type) noexcept {
    switch (type) {
        case MessageType::Add:
            return "Add";
        case MessageType::Cancel:
            return "Cancel";
        case MessageType::Modify:
            return "Modify";
        case MessageType::Market:
            return "Market";
    }
    return "MessageType(?)";
}

namespace {

std::string_view trim(std::string_view text) {
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t' || text.front() == '\r')) {
        text.remove_prefix(1);
    }
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r')) {
        text.remove_suffix(1);
    }
    return text;
}

std::vector<std::string_view> split(std::string_view line) {
    std::vector<std::string_view> parts;
    while (!line.empty()) {
        while (!line.empty() && (line.front() == ' ' || line.front() == '\t')) {
            line.remove_prefix(1);
        }
        if (line.empty()) {
            break;
        }
        std::size_t n = 0;
        while (n < line.size() && line[n] != ' ' && line[n] != '\t') {
            ++n;
        }
        parts.push_back(line.substr(0, n));
        line.remove_prefix(n);
    }
    return parts;
}

bool parse_u64(std::string_view text, std::uint64_t& out) {
    const char* begin = text.data();
    const char* end = text.data() + text.size();
    const auto result = std::from_chars(begin, end, out);
    return result.ec == std::errc{} && result.ptr == end;
}

bool parse_i64(std::string_view text, std::int64_t& out) {
    const char* begin = text.data();
    const char* end = text.data() + text.size();
    const auto result = std::from_chars(begin, end, out);
    return result.ec == std::errc{} && result.ptr == end;
}

bool parse_side(std::string_view text, Side& side) {
    if (text == "B") {
        side = Side::Buy;
        return true;
    }
    if (text == "S") {
        side = Side::Sell;
        return true;
    }
    return false;
}

std::string line_error(std::size_t line_no, std::string_view detail) {
    return "line " + std::to_string(line_no) + ": " + std::string(detail);
}

}  // namespace

std::vector<Message> parse_messages(std::string_view text, std::string& error) {
    error.clear();
    std::vector<Message> messages;
    std::size_t line_no = 0;
    while (!text.empty()) {
        ++line_no;
        const std::size_t nl = text.find('\n');
        std::string_view line = nl == std::string_view::npos ? text : text.substr(0, nl);
        text = nl == std::string_view::npos ? std::string_view{} : text.substr(nl + 1);
        line = trim(line);
        if (line.empty() || line.front() == '#') {
            continue;
        }

        const std::vector<std::string_view> parts = split(line);
        Message message;
        std::uint64_t id = 0;
        if (parts.empty() || !parse_u64(parts.size() > 1 ? parts[1] : "", id)) {
            error = line_error(line_no, "expected a message type and an order id");
            return {};
        }
        message.id = OrderId{id};

        if (parts[0] == "A") {
            std::int64_t price = 0;
            std::int64_t quantity = 0;
            if (parts.size() != 5 || !parse_side(parts[2], message.side) ||
                !parse_i64(parts[3], price) || !parse_i64(parts[4], quantity)) {
                error = line_error(line_no, "add must be: A <id> <B|S> <price_ticks> <quantity>");
                return {};
            }
            message.type = MessageType::Add;
            message.price = Price{price};
            message.quantity = Quantity{quantity};
        } else if (parts[0] == "C") {
            if (parts.size() != 2) {
                error = line_error(line_no, "cancel must be: C <id>");
                return {};
            }
            message.type = MessageType::Cancel;
        } else if (parts[0] == "M") {
            std::int64_t price = 0;
            std::int64_t quantity = 0;
            if (parts.size() != 4 || !parse_i64(parts[2], price) ||
                !parse_i64(parts[3], quantity)) {
                error = line_error(line_no, "modify must be: M <id> <price_ticks> <quantity>");
                return {};
            }
            message.type = MessageType::Modify;
            message.price = Price{price};
            message.quantity = Quantity{quantity};
        } else if (parts[0] == "K") {
            std::int64_t quantity = 0;
            if (parts.size() != 4 || !parse_side(parts[2], message.side) ||
                !parse_i64(parts[3], quantity)) {
                error = line_error(line_no, "market must be: K <id> <B|S> <quantity>");
                return {};
            }
            message.type = MessageType::Market;
            message.quantity = Quantity{quantity};
        } else {
            error = line_error(line_no, "unknown message type");
            return {};
        }
        messages.push_back(message);
    }
    return messages;
}

std::vector<Message> load_messages(const std::string& path, std::string& error) {
    std::ifstream in(path);
    if (!in) {
        error = "cannot open " + path;
        return {};
    }
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return parse_messages(buffer.str(), error);
}

}  // namespace orderbook
