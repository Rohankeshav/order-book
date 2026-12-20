#include "orderbook/replay.hpp"

#include <gtest/gtest.h>

#include <string>

namespace orderbook {
namespace {

TEST(MessageParseTest, ParsesEachMessageTypeAndSkipsComments) {
    const std::string text =
        "# comment\n"
        "\n"
        "A 1 B 10000 10\n"
        "C 1\n"
        "M 2 10005 3\n"
        "K 3 S 4\n";
    std::string error;
    const std::vector<Message> messages = parse_messages(text, error);
    ASSERT_TRUE(error.empty()) << error;
    ASSERT_EQ(messages.size(), 4u);
    EXPECT_EQ(messages[0],
              (Message{MessageType::Add, OrderId{1}, Side::Buy, Price{10000}, Quantity{10}}));
    EXPECT_EQ(messages[1].type, MessageType::Cancel);
    EXPECT_EQ(messages[1].id, OrderId{1});
    EXPECT_EQ(messages[2].type, MessageType::Modify);
    EXPECT_EQ(messages[2].price, Price{10005});
    EXPECT_EQ(messages[3],
              (Message{MessageType::Market, OrderId{3}, Side::Sell, Price{0}, Quantity{4}}));
}

TEST(MessageParseTest, RejectsBadLinesAndNamesTheLine) {
    std::string error;
    EXPECT_TRUE(parse_messages("A 1 B 10000\n", error).empty());
    EXPECT_NE(error.find("line 1"), std::string::npos);

    EXPECT_TRUE(parse_messages("A 1 B 10.5 2\n", error).empty());
    EXPECT_FALSE(error.empty());

    EXPECT_TRUE(parse_messages("Z 1\n", error).empty());
    EXPECT_NE(error.find("unknown"), std::string::npos);

    EXPECT_TRUE(parse_messages("A 1 X 100 2\n", error).empty());
}

TEST(ReplayTest, HandSampleProducesTheExpectedTrades) {
    // Walk through data/sample_messages.txt by hand:
    // 1 and 2 rest as bids at 10000. 3 rests as an ask at 10010.
    // 4 is a sell at 10000: it fills bid 1 completely (10) and bid 2 for 2,
    // leaving bid 2 with 3. Trade prices are the resting bid price, 10000.
    // 5 is a market buy for 4 and hits ask 3 at 10010.
    // Modify of 2 to 10010 then crosses the remaining ask 3 (4 left) ...
    // After the market buy, ask 3 has 4 left. Modify lifts bid 2 to 10010,
    // which takes those 4 and rests the leftover 1 at 10010. Then cancel 3
    // is rejected because 3 is already gone. Ask 6 rests. Cancel 99 is rejected.
    std::string error;
    const std::vector<Message> messages = load_messages(OB_SAMPLE_PATH, error);
    ASSERT_TRUE(error.empty()) << error;

    MatchingEngine engine;
    const ReplayResult result = replay(engine, messages);
    ASSERT_EQ(result.trades.size(), 4u);
    EXPECT_EQ(result.trades[0],
              (Trade{OrderId{4}, OrderId{1}, Price{10000}, Quantity{10}, Side::Sell}));
    EXPECT_EQ(result.trades[1],
              (Trade{OrderId{4}, OrderId{2}, Price{10000}, Quantity{2}, Side::Sell}));
    EXPECT_EQ(result.trades[2],
              (Trade{OrderId{5}, OrderId{3}, Price{10010}, Quantity{4}, Side::Buy}));
    EXPECT_EQ(result.trades[3],
              (Trade{OrderId{2}, OrderId{3}, Price{10010}, Quantity{4}, Side::Buy}));
    EXPECT_EQ(result.rejected, 2u);  // cancel 3 (already filled) and cancel 99
    EXPECT_EQ(engine.book().best_bid(), Price{10010});
    EXPECT_EQ(engine.book().best_ask(), Price{10020});
}

TEST(ReplayTest, MissingFileSetsError) {
    std::string error;
    EXPECT_TRUE(load_messages("no-such-orderbook-file.txt", error).empty());
    EXPECT_NE(error.find("cannot open"), std::string::npos);
}

}  // namespace
}  // namespace orderbook
