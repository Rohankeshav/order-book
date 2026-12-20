#pragma once

#include <cstddef>
#include <cstdint>
#include <list>
#include <map>
#include <optional>
#include <unordered_map>
#include <vector>

#include "orderbook/types.hpp"

namespace orderbook {

// One order sitting on the book. `quantity` is what is still open, which in M2
// is always the size that was added, and in M3 shrinks as the order fills.
struct RestingOrder {
    OrderId id;
    Side side{Side::Buy};
    Price price;
    Quantity quantity;

    friend constexpr bool operator==(const RestingOrder&, const RestingOrder&) = default;
};

// Why an add, cancel or modify was refused. std::nullopt from those methods
// means the request was applied.
enum class BookError : std::uint8_t {
    InvalidOrder,      // failed validate()
    MarketOrder,       // market orders never rest; matching handles them in M3
    DuplicateOrderId,  // that id is already resting
    UnknownOrderId,    // cancel/modify of an id that is not on the book
};

// A limit order book with price-time priority.
//
// Bids are kept highest price first, asks lowest price first. At one price,
// orders are kept in the order they arrived: the front of the list traded
// first once matching exists (M3).
//
// Lookup by id is a hash map, so cancel does not scan the book. Each map entry
// stores the price level and an iterator to the order inside that level's
// list. std::list iterators stay valid when other orders are inserted or
// erased, which is why the level uses a list rather than a vector.
//
// M2 does not match. A bid priced through the best ask simply rests, and the
// book can be crossed. M3 matches before an order is allowed to rest.
class OrderBook {
  public:
    // Rests a limit order. Rejects anything validate() rejects, market orders,
    // and ids that are already on the book.
    [[nodiscard]] std::optional<BookError> add(const Order& order);

    // Removes a resting order. Unknown ids are rejected and change nothing.
    [[nodiscard]] std::optional<BookError> cancel(OrderId id);

    // Changes the price and/or the open quantity of a resting order.
    //
    // A pure size decrease at the same price keeps time priority: the order
    // stays where it is in the queue. A price change, or a size increase,
    // loses time priority: the order moves to the back of the queue at the
    // (possibly new) price. That is the usual exchange rule, and it stops a
    // trader from jumping the queue by raising size.
    //
    // The new quantity must be positive and the new price must be positive.
    // Modify does not change the order's side or id.
    [[nodiscard]] std::optional<BookError> modify(OrderId id, Price new_price,
                                                  Quantity new_quantity);

    [[nodiscard]] std::optional<Price> best_bid() const;
    [[nodiscard]] std::optional<Price> best_ask() const;

    // Total open quantity at one price, or 0 if nothing rests there.
    [[nodiscard]] Quantity quantity_at(Side side, Price price) const;

    [[nodiscard]] bool contains(OrderId id) const;
    [[nodiscard]] std::size_t order_count() const noexcept { return index_.size(); }

    // Snapshot of every resting order, bids from best to worst then asks from
    // best to worst. Within a price, time order. Used by tests and, later, by
    // the reference-model comparison.
    [[nodiscard]] std::vector<RestingOrder> snapshot() const;

    // Orders resting at one price, in time priority. Empty if the level is empty.
    [[nodiscard]] std::vector<RestingOrder> orders_at(Side side, Price price) const;

    // The resting order with this id, if it is on the book.
    [[nodiscard]] std::optional<RestingOrder> find(OrderId id) const;

    // The order at the front of the best level on `side`: the oldest bid at the
    // best bid, or the oldest ask at the best ask. Used by the matching engine.
    [[nodiscard]] std::optional<RestingOrder> front(Side side) const;

    // Fills `quantity` of the front order on `side`. `quantity` must be positive
    // and no larger than that order's open size. A full fill removes the order.
    // A partial fill leaves it at the front of its queue, with priority kept.
    void fill_front(Side side, Quantity quantity);

  private:
    using Level = std::list<RestingOrder>;

    struct Location {
        Side side{Side::Buy};
        Price price;
        Level::iterator position;
    };

    // Bids sort descending so begin() is the best bid. Asks use the default
    // ascending order so begin() is the best ask.
    std::map<Price, Level, std::greater<Price>> bids_;
    std::map<Price, Level, std::less<Price>> asks_;
    std::unordered_map<std::uint64_t, Location> index_;

    Level& level_for(Side side, Price price);
    const Level* find_level(Side side, Price price) const;
    void erase_if_empty(Side side, Price price);
    void rest(const RestingOrder& order);
};

[[nodiscard]] std::string_view to_string(BookError error) noexcept;

}  // namespace orderbook
