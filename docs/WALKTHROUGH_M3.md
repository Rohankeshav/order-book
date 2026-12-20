# M3 walkthrough: the matching engine

This document explains every file added or changed in M3, why it exists, and the trade-offs
behind it. Read it alongside the code.

**What M3 delivers:** a `MatchingEngine` that accepts limit and market orders, fills them against
the book, emits trades in the order they happened, and rests any unfilled limit size. Partial
fills are supported. After every submit the book is uncrossed.

---

## 1. File by file

### `include/orderbook/matching.hpp` and `src/matching.cpp`
- `SubmitResult` carries the outcome of one submit: an optional error, the trades in order, the
  unfilled size, and whether a limit remainder rested.
- `MatchingEngine::submit` validates the order, rejects a duplicate id, matches, then rests a
  limit remainder. A market remainder is cancelled and never rests.
- Matching walks the opposite side: best price first, and at that price the oldest order first.
  Each fill is `min(incoming remaining, resting open size)`. The trade price is the resting
  order's price.
- A limit buy crosses while the best ask is at or below its price. A limit sell crosses while
  the best bid is at or above its price. A market order crosses any resting price.
- `cancel` forwards to the book.
- `modify` keeps the M2 priority rule. A size decrease at the same price is applied in place and
  cannot create a cross. Any other change cancels the order and submits it again, so a new price
  that crosses the book matches instead of resting through it.

### `include/orderbook/book.hpp` and `src/book.cpp`
Three methods were added for the engine:
- `find` returns a resting order by id.
- `front` returns the oldest order at the best price on one side.
- `fill_front` reduces that order, and removes it when its open size reaches zero. A partial
  fill leaves the order at the front, so it keeps time priority.

`add` itself still only rests. Matching is the engine's job, so the M2 book tests stay valid.

### `tests/matching_test.cpp`
Covers a full fill, a partial fill of the resting order, a partial fill that rests the incoming
remainder, price-then-time order across several trades, a limit that does not cross, market
orders including an empty book, the sell side, rejection without trading, modify that keeps
priority, and modify that crosses and matches.

### `CMakeLists.txt` and `tests/CMakeLists.txt`
`src/matching.cpp` joins the library. `matching_test.cpp` joins the tests.

---

## 2. Design choices and alternatives

### Trade at the resting price
The order that was already on the book set the price. An incoming buy limited at 101 that hits
an ask at 100 trades at 100. The aggressor gets the better price, which is the usual exchange
rule. The alternative, trading at the incoming limit, would give the resting order a worse price
than it asked for.

### Market remainder is cancelled
A market order has no price to rest at. Unfilled market size is reported in `unfilled` and
dropped. The alternative, converting the remainder to a limit at the last trade price, is a
different order type and is not in this milestone.

### Limit remainder rests
Whatever a limit order does not fill is added to the book at its limit price, with the original
id. Because matching runs first, that remainder cannot cross the book.

### One incoming order, many trades
A single submit can fill against several resting orders and several prices. The trades are
appended in match order, which is the order a listener should see them.

### Modify that changes price goes through submit
After M3 the book is kept uncrossed. A modify that changes price, or increases size, is a cancel
plus a new submit. The new submit can trade. A pure size decrease stays in place: it cannot
cross, and it keeps the M2 priority rule.

### `fill_front` ignores a bad fill size
The engine is the only caller, and it only asks for a positive fill no larger than the resting
size. A bad call returns without changing the book rather than throwing. The matching tests
would fail if the engine asked for the wrong size, because quantities and trade sizes are
checked directly.

---

## 3. How to check M3

```bash
cmake --preset debug
cmake --build --preset debug -j
ctest --preset debug
```

Checked on Ubuntu 24.04 with GCC 13.3.0 and Clang 18.1.3: no warnings, 82 tests pass in Debug.

---

## 4. Likely interview questions

**Q1. In what order are resting orders filled?**
Best price first, then oldest order at that price. The engine repeatedly takes `front` of the
opposite side and stops when the incoming size is gone or the next resting price no longer
crosses.

**Q2. What price does a trade print at?**
The resting order's price. The incoming order is the aggressor; the order that was waiting set
the price.

**Q3. What happens to an unfilled market order?**
The unfilled size is returned and the order is not placed on the book. A market order has no
limit price to rest at.

**Q4. What happens to an unfilled limit order?**
The remainder rests at the limit price. Matching has already removed everything it could trade
with, so the book stays uncrossed.

**Q5. How is a partial fill represented?**
One trade for the filled size. The resting order stays on the book with its open quantity
reduced, still at the front of its price level.

**Q6. Why does a price-changing modify go through submit?**
So a modify cannot leave the book crossed. Cancel-and-resubmit also applies the rule that a
price change loses time priority.

**Q7. Can the same id be submitted twice?**
Not while the first order is still resting. Submit returns `DuplicateOrderId` and does not
trade. After the order is fully filled or cancelled, the id is free again.

**Q8. What does the engine do with an invalid order?**
It returns `InvalidOrder`, emits no trades, and leaves the book unchanged.
