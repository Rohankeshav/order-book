# M2 walkthrough: the limit order book

This document explains every file added or changed in M2, why it exists, and the trade-offs
behind it. Read it alongside the code.

**What M2 delivers:** an `OrderBook` that rests limit orders, cancels them, and modifies them,
with price-time priority and a best bid and best ask. M2 does **not** match. A bid priced through
the best ask simply rests, and the book can be crossed. Matching is M3.

---

## 1. File by file

### `include/orderbook/book.hpp` and `src/book.cpp`
The book itself.

- `RestingOrder` is what the book stores: id, side, price, and the quantity still open. In M2 the
  open quantity is the size that was added. M3 will shrink it as orders fill.
- `BookError` is the reason an add, cancel, or modify was refused. The methods return
  `std::optional<BookError>`; `std::nullopt` means the request was applied. A rejected request
  leaves the book unchanged.
- `OrderBook::add` rejects a market order, anything `validate()` rejects, and an id that is
  already resting. Otherwise the order goes to the back of the queue at its price.
- `OrderBook::cancel` removes a resting order by id. An unknown id is rejected.
- `OrderBook::modify` changes price and/or open quantity. The rule:
  - Same price, and the new size is the same or smaller: the order keeps its place in the queue.
  - Price change, or size increase: the order loses time priority and moves to the back of the
    queue at the new price.
  - New size or new price that is not positive: rejected.
- `best_bid` / `best_ask` return the best price on each side, or `std::nullopt` if that side is
  empty.
- `quantity_at` sums the open quantity at one price.
- `orders_at` returns the queue at one price, oldest first.
- `snapshot` returns every resting order: bids from best to worst, then asks from best to worst,
  and within a price in time order. Tests use it; M5's reference comparison will too.

Internal structure:

- Bids live in `std::map<Price, Level, std::greater<Price>>`, so `begin()` is the best bid.
- Asks live in `std::map<Price, Level>`, so `begin()` is the best ask.
- A `Level` is a `std::list<RestingOrder>`. The front of the list arrived first.
- `index_` maps order id to `{side, price, iterator}`. Cancel finds the order without scanning.
  `std::list` iterators stay valid when other orders are inserted or erased, which is why the
  level is a list and not a vector.

### `tests/book_test.cpp`
Covers best prices, arrival order at one price, cancel from the middle of a queue, both modify
rules, rejection cases, id reuse after cancel, snapshot order, and the deliberate M2 behaviour
that crossing orders rest without matching.

### `CMakeLists.txt` and `tests/CMakeLists.txt`
`src/book.cpp` joins `orderbook_core`. `book_test.cpp` joins the test binary.

### `README.md`
Status and roadmap updated. M2 is described; matching is still listed as M3.

---

## 2. Design choices and alternatives

### `std::map` of price levels vs a flat price ladder
A ladder is a vector indexed by tick. Best bid and best ask are then a scan or a cached index,
and lookup by price is O(1). It needs a known price range, and a sparse book wastes memory on
empty ticks. `std::map` needs no range, stays small when few prices are live, and is the
structure this project can explain line by line. M6 compares against an even simpler `std::map`
version; the map is the baseline a reader already understands.

### `std::list` per level vs `std::vector` or an intrusive list
The queue has to support "erase this order" when it is cancelled, and the id index stores a
handle to that order. A vector's iterators are invalidated by erase, so the index would have to
be rebuilt or store an index that shifts. A `std::list` iterator stays valid until that one node
is erased. An intrusive list would avoid the list node's separate allocation, at the cost of
manual pointer wiring that is harder to explain and easier to get wrong. The list is the clear
choice for M2. M6 measures the memory cost of a resting order so that choice has a number
attached.

### Hash map from id to iterator vs scanning the book on cancel
Cancel and modify name an order id, not a price. Scanning every level would make cancel linear
in the number of resting orders. The hash map makes the lookup expected constant time. The cost
is keeping the index in sync on every add, cancel, and priority-losing modify. Each of those
paths updates both structures together, and the tests check that a cancelled id is gone.

### Modify: keep priority on a size decrease, lose it otherwise
This is the usual price-time rule. Reducing size does not disadvantage anyone behind you, so the
order keeps its place. Increasing size, or changing price, is treated as a new arrival at the
back of the queue, so a trader cannot jump the queue by editing an order. The alternative,
always losing priority, is simpler and harsher. The alternative, always keeping priority, lets
an order grow in place ahead of orders that arrived earlier at the new size. The tests pin both
halves of the rule.

### Returning `std::optional<BookError>` vs throwing vs a bool
A rejected order is a normal event, not an exceptional one: a duplicate id or an unknown cancel
will happen in a replay. An error code keeps the book free of exceptions on that path and makes
the reason visible to the caller. A bool would hide the reason. The tests assert the specific
`BookError`.

### M2 rests crossing orders
Matching is a separate milestone so the book can be tested on its own: add, cancel, modify,
priority, best prices. Allowing a crossed book in M2 is deliberate and documented. M3 changes
the path that accepts a new order so a marketable order matches before any remainder rests.
The M2 test `CrossingOrdersRestWithoutMatching` records the current rule so the change in M3 is
visible.

### Id reuse after cancel
Once an id leaves the book, the same id may be added again. The book only requires that ids of
*currently resting* orders are unique. A replay that reuses an id after a cancel is accepted.
The alternative, remembering every id ever seen, needs unbounded memory and is not required by
the milestones.

---

## 3. How to check M2

```bash
cmake --preset debug
cmake --build --preset debug -j
ctest --preset debug
```

Checked on Ubuntu 24.04 with GCC 13.3.0 and Clang 18.1.3: no warnings, 69 tests pass in Debug,
67 in Release.

---

## 4. Likely interview questions

**Q1. How does the book enforce price-time priority?**
Price priority comes from the maps: bids sorted high to low, asks low to high. Time priority
comes from the list at each price: a new order is pushed to the back, and the front arrived
first.

**Q2. Why is each price level a `std::list`?**
Cancel has to erase one order from the middle of a queue, and the id index holds an iterator to
that order. List iterators stay valid when other nodes are inserted or erased. Vector iterators
do not.

**Q3. Why keep a hash map from id to the order's location?**
Cancel and modify are given an id. Without the index, the book would scan every level. The index
makes that lookup expected constant time. Every add, cancel, and priority-losing modify updates
the index in the same function that updates the lists.

**Q4. What happens to time priority on a modify?**
A size decrease at the same price keeps priority. A size increase or a price change loses it:
the order moves to the back of the queue. That stops an order from growing in place ahead of
orders that were already waiting.

**Q5. Why can the book be crossed in M2?**
M2 is the resting book only. Matching is M3. Keeping them separate means the book's add, cancel,
modify, and priority rules can be tested without the matching loop. The crossed-book test
records that M2 rule explicitly.

**Q6. What does `add` do with a market order?**
It rejects it with `BookError::MarketOrder`. A market order has no price to rest at. M3's
matching engine is what accepts market orders, and it never puts them on the book.

**Q7. What does a rejected request change?**
Nothing. Duplicate ids, unknown ids, invalid prices and quantities, and market orders all return
an error and leave best bid, best ask, and the queues as they were. The rejection tests check
the book afterwards, not only the error code.

**Q8. Why not use a price ladder?**
A ladder is faster when the price range is known and tight. This book does not assume a range.
`std::map` handles any positive tick price, and the code stays short enough to explain. If a
later measurement showed the map was the bottleneck, a ladder would be the next structure to
try, with the range as an explicit input.
