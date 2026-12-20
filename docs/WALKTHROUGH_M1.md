# M1 walkthrough: skeleton, integer-tick prices, order and trade types

This document explains every file added in M1, why it exists, and the trade-offs behind it.
Read it alongside the code; each section points at the file it describes.

**What M1 delivers:** a C++20 CMake project that builds with strict warnings, runs AddressSanitizer
and UndefinedBehaviorSanitizer in Debug, and defines the value types every later milestone will
use: `Price` as integer ticks, `Order`, and `Trade`. M1 has no order book and no matching yet;
those are M2 and M3.

---

## 1. File by file

### `CMakeLists.txt`
The root build file. It:

- Requires CMake 3.25, because that is when `CMakePresets.json` reached a stable, widely
  available version that both GCC and Clang toolchains on Ubuntu 24.04 understand.
- Sets `CMAKE_CXX_STANDARD 20`, `CMAKE_CXX_STANDARD_REQUIRED ON`, and `CMAKE_CXX_EXTENSIONS OFF`.
  Extensions off means `-std=c++20`, not `-std=gnu++20`, so the code stays portable.
- Defaults a single-config generator with no `CMAKE_BUILD_TYPE` to Debug, so a plain
  `cmake -B build` gets sanitizers and debug symbols instead of an unoptimised, undebuggable build.
- Exposes three options: `OB_BUILD_TESTS`, `OB_WARNINGS_AS_ERRORS`, `OB_ENABLE_SANITIZERS`.
- Builds one library, `orderbook_core` (aliased as `orderbook::core`), from `src/price.cpp` and
  `src/types.cpp`. Public headers live in `include/`.

Sanitizer flags are applied globally (`add_compile_options` / `add_link_options`), not per target,
so GoogleTest is instrumented the same way as our code. ASan cannot reliably catch a bug that
crosses an uninstrumented library boundary.

### `cmake/CompilerWarnings.cmake`
`ob_set_warnings(<target>)` turns on a strict warning set for **our** targets only. GoogleTest is
not passed through it: we cannot fix warnings in code we do not own, and treating those as errors
would make the build fail for reasons outside this repo.

The set is `-Wall -Wextra -Wpedantic` plus flags that catch bugs the basics miss:

- `-Wshadow`: a local that hides a member or parameter.
- `-Wconversion` and `-Wsign-conversion`: silent narrowing, and mixing signed with unsigned.
  These matter here because prices and quantities are signed integers and ids are unsigned.
- `-Wfloat-equal` and `-Wdouble-promotion`: prices must never be floating point, so any accidental
  `float`/`double` comparison or promotion is a warning.
- `-Wold-style-cast`: forces `static_cast` / `std::int64_t{...}` so conversions are visible.

GCC gets a few extra flags Clang does not implement (`-Wduplicated-cond`, `-Wlogical-op`, …).
`OB_WARNINGS_AS_ERRORS` adds `-Werror`. The `debug` and `release` presets turn it on.

### `cmake/Sanitizers.cmake`
`ob_enable_sanitizers()` adds `-fsanitize=address,undefined` to **Debug** builds only, using
generator expressions (`$<$<CONFIG:Debug>:...>`) so it also works with multi-config generators.

- AddressSanitizer catches out-of-bounds access, use-after-free, and similar memory errors.
- UndefinedBehaviorSanitizer catches signed overflow, invalid shifts, and other undefined behaviour.
- `-fno-sanitize-recover=all` aborts on the first UBSan report instead of printing and continuing,
  so a test that triggers undefined behaviour fails rather than passing.
- `-fno-omit-frame-pointer` keeps sanitizer stack traces readable.

Release builds stay uninstrumented. Sanitizers slow code down enough that any M6 benchmark run
under them would be meaningless.

MSVC is skipped. This project is developed and measured on Linux; Windows support is not an M1 goal.

### `CMakePresets.json`
Two named configurations so nobody has to remember the flags:

| Preset | Build type | Sanitizers | Warnings as errors |
|---|---|---|---|
| `debug` | Debug | on | on |
| `release` | Release (`-O3`) | off | on |

Each preset writes to `build/<name>`, so a Debug tree and a Release tree can exist at once.
`CXX=g++ cmake --preset debug` picks the compiler on the first configure.

### `.clang-format`
Google style with 4-space indent and a 100-column limit. The parse-test tables are wrapped in
`clang-format off` / `on` because the formatter otherwise packs several cases onto one line and
the comments stop lining up with the inputs they describe.

### `.gitignore`
Ignores CMake build trees (`build/`), editor state, and `compile_commands.json` (CMake regenerates
it; `CMAKE_EXPORT_COMPILE_COMMANDS` is on so clang-tidy and editors can find it).

### `include/orderbook/price.hpp` and `src/price.cpp` (the most important files in M1)
`Price` is a strong type around `std::int64_t ticks`. One tick is `10^-decimals` of the quote
currency; that scale is a property of the instrument, not of `Price`. With `decimals = 2`,
`Price{10125}` means 101.25.

Why integer ticks, never `double` or `float`:

- Binary floating point cannot represent most decimal fractions. `0.1 + 0.2 != 0.3`. Two orders
  that a trader would call "the same price" can fail to compare equal.
- Prices will be keys in the book (M2). Map lookup and price-time priority both need exact equality.
- Integer comparison is a single instruction and has no NaN edge cases.

The type is signed because some instruments trade at negative prices: calendar spreads, and WTI
crude on 20 April 2020. Whether a *particular order* may have a non-positive limit price is a
business rule, checked by `validate()` in `types.hpp`, not by `Price` itself.

`parse_price(text, decimals)` turns a decimal string into ticks. Accepted grammar: optional `-`,
one or more digits, optionally `.` and one or more digits. It returns `std::nullopt` rather than
rounding or guessing when:

- the text is not in that grammar (`""`, `"+1"`, `".5"`, `"1."`, `"1e3"`, `" 1"`),
- there are more fractional digits than `decimals` and the extra digits are not all zero
  (`"101.255"` with two decimals is rejected; `"101.250"` is accepted),
- the value does not fit in `int64_t` ticks,
- `decimals` is outside `[0, 18]`. 10^18 is the largest power of ten that fits in `int64_t`.

Shorter fractions are padded: `"101.2"` with two decimals is 10120 ticks.

The parser accumulates the **magnitude** in `uint64_t`, not `int64_t`. `INT64_MIN` is
-9223372036854775808, whose positive counterpart does not fit in `int64_t`. Accumulating a signed
value and then negating cannot represent that price. The magnitude may reach 2^63; a positive
result larger than `INT64_MAX` is then rejected, and a negative result of magnitude 2^63 becomes
`INT64_MIN`. Every multiply-and-add is checked *before* it happens, because unsigned overflow
wraps and signed overflow is undefined behaviour.

`format_price(price, decimals)` is the inverse: every `Price` formats to a string that
`parse_price` reads back as the same value, including `INT64_MIN`. The magnitude is taken in
unsigned arithmetic (`0 - raw`) so that negating `INT64_MIN` is well defined.

`operator<<` prints `Price{10125 ticks}` so a failing GoogleTest assertion shows the tick count,
not an opaque object.

### `include/orderbook/types.hpp` and `src/types.cpp`
The rest of the vocabulary M2 and M3 will use.

**`OrderId` and `Quantity`** are strong types, like `Price`. The constructor is `explicit`, so
`Order::limit(id, side, quantity, price)` does not compile: the compiler rejects mixed-up
arguments. Each wrapper is a single integer, so there is no runtime cost. Tests `static_assert`
that the conversions are not implicit.

`Quantity` is signed on purpose. Matching subtracts fill size from remaining size. With an
unsigned type, a bug that subtracts past zero wraps to about 1.8×10^19 shares. With a signed type
the result goes negative, which validation and later assertions can catch.

**`Side`** is `Buy` or `Sell`, stored in one byte. `opposite()` returns the other side.

**`OrderType`** is `Limit` (rests on the book if it cannot fill immediately) or `Market` (fills
against whatever is on the book and never rests). Both are defined now so `Order` and `validate()`
do not have to change shape in M3.

**`Order`** is the order as submitted: id, side, type, price, quantity. `quantity` is the full
size requested. How much is still open belongs to the book (M2) and the matching engine (M3).

A market order has no price. Instead of `std::optional<Price>`, which would make the price field
larger and add a branch on every read, market orders carry `Price{0}`. That value cannot be
mistaken for a real limit price because `validate()` requires limit prices to be positive. Callers
build orders with `Order::limit` and `Order::market` so that rule is applied for them.

`sizeof(Order)` is 32 bytes on the compilers this was checked with: three 8-byte integers, two
1-byte enums, and padding to the struct's 8-byte alignment. That is half a 64-byte cache line.
The test asserts `sizeof(Order) <= 32` so a later field cannot silently bloat it.

**`Trade`** is one fill: the aggressor (incoming) order id, the resting order id, the trade price,
the filled quantity, and the aggressor's side. By exchange convention the trade happens at the
resting order's price. `sizeof(Trade)` is 40 bytes.

**`validate(order)`** is `constexpr` and returns `std::optional<OrderError>`: `std::nullopt` means
the order is valid. The rules are:

- quantity must be positive,
- a limit order must have a positive price,
- a market order must have price 0.

It does not yet check duplicate ids, tick-size alignment, or whether a price is inside a band;
those need the book or the instrument definition.

**Printing.** `to_string` and `operator<<` exist so tests and later debug logs can print a side,
an order, or a trade as readable text. The fallback `"Side(?)"` after each switch covers an enum
value that was produced by an invalid cast; the switches themselves are exhaustive for the real
enumerators, so `-Wswitch` would still fire if a new enumerator were added and forgotten.

### `tests/CMakeLists.txt`
Downloads GoogleTest 1.15.2 as a release tarball and checks its SHA-256. A changed or tampered
download fails the configure step instead of silently building something else. `BUILD_GMOCK` is
off because M1 does not use mocks. `gtest_discover_tests` registers each `TEST` / `TEST_P` case
with CTest individually, so `ctest` reports the failing case by name.

It also builds `sanitizer_check` in Debug and registers two CTest cases. Each case passes only if
the sanitizer's own report text appears in the output (`AddressSanitizer: heap-buffer-overflow`
and `runtime error: signed integer overflow`). Matching the report is stricter than "the process
exited non-zero", which any unrelated crash would also satisfy. These two tests are the evidence
that the sanitizer flags were actually compiled in.

### `tests/price_test.cpp`
Table-driven tests for `parse_price`: accepted inputs and their tick values, and rejected inputs.
The tables include the `int64_t` extremes, negative prices, padding, trailing zeros beyond a tick,
and inputs that are finer than one tick. Separate tests cover formatting, the `INT64_MIN` format
case, out-of-range `decimals`, and a round trip from ticks to string and back.

`TickArithmeticIsExactWhereDoubleIsNot` is the one-line demonstration of why ticks exist:
`"0.10"` plus `"0.20"` equals `"0.30"` in ticks.

### `tests/types_test.cpp`
Compile-time checks (`static_assert`) that the core types are trivially copyable, that the strong
types do not convert from raw integers, and that `validate` / `opposite` work in a constant
expression. Runtime tests cover the factories, equality, each `validate` rejection, and the
printed text.

### `tests/sanitizer_check.cpp`
A program that contains two real bugs on purpose: a heap read one past the end of a
`std::vector`, and a signed `int` overflow. The index and the addend come from `argc` so the
compiler cannot prove the bug at compile time and optimise it away. Run without sanitizers, both
paths print a result and exit 0. Run with the Debug flags, ASan and UBSan abort with the reports
the CTest cases look for.

### `README.md`
Project goal, M1–M7 roadmap, and the commands to configure, build, and test. The results section
says plainly that nothing has been measured yet. Benchmarks arrive in M6.

### `LICENSE`
MIT, matching the P1 repo.

---

## 2. Design choices and alternatives

### Integer ticks vs `double` vs `Decimal` / fixed-point library
`double` is the usual first instinct and the wrong one: prices would not compare equal, and a
price could not be a reliable map key. A decimal library (`std::decimal` is not in C++20;
third-party options exist) keeps base-10 fractions but adds a dependency and a heavier type.
Integer ticks are what exchanges actually use on the wire: ITCH and similar feeds send prices as
integers with a separately stated scale. `Price` is one `int64_t`, trivial to copy, and exact.

The scale (`decimals`) is passed into parse and format rather than stored on every `Price`.
Storing it would make every price larger and would allow two prices with different scales to be
compared by mistake. The book in later milestones will be for one instrument at a time, with one
scale.

### Refusing sub-tick prices vs rounding them
Rounding `"101.255"` to `"101.26"` or `"101.25"` would hide a bad message. A feed or a client that
sends a price the instrument cannot quote is wrong, and the replay in M4 should surface that.
Trailing zeros are not a sub-tick price (`"101.250"` is exactly 10125 ticks at two decimals), so
those are accepted.

### Strong types vs raw integers vs `enum class` only
Raw `int64_t` for id, price, and quantity makes it easy to swap arguments and still compile.
A single `using Price = int64_t` alias does not help: aliases are the same type. A struct with an
explicit constructor is a different type, costs nothing at runtime, and still converts to the
underlying integer when we ask for `.ticks` or `.value`.

### Signed vs unsigned quantity
Unsigned looks natural because a share count is never negative. The failure mode is the problem:
unsigned subtraction wraps, and the wrapped value looks like a huge valid size. Signed subtraction
goes negative, which is obviously wrong. Validation rejects non-positive quantities on the way in;
later milestones can assert that remaining quantity never goes negative.

### Market-order price: `Price{0}` vs `std::optional<Price>` vs a separate type
`std::optional<Price>` is the most explicit, and it makes `Order` larger. Two structs (`LimitOrder`
and `MarketOrder`) are the most type-safe, and they force every book method to be overloaded or
templated. The sentinel works because limit prices must be positive, which `validate()` already
enforces, and because callers are expected to use the factories. The cost is that a default-
constructed or hand-filled `Order` can be inconsistent; `validate()` is the check for that.

### `constexpr` validation vs throwing constructors
Throwing from a constructor would make `Order` harder to use in constexpr tests and in later
hot paths where an error is an ordinary rejected message, not an exceptional event. Returning an
error code keeps `Order` a trivial aggregate. The trade-off is that nothing *forces* a caller to
call `validate()`; M2 and M3 will call it at the book boundary.

### FetchContent vs system GoogleTest vs a git submodule
A system package (`libgtest-dev`) differs by distro and version. A submodule pins the version but
needs `git submodule update` and vendors a large tree. FetchContent downloads a pinned release
tarball and checks its hash, so a fresh clone builds with only CMake and a compiler, and two
machines compile the same GoogleTest. The cost is a network fetch on the first configure.

### Global sanitizer flags vs per-target flags
Per-target flags are tidier, but an uninstrumented GoogleTest (or, later, a benchmark library)
can hide bugs that cross the boundary. Global flags for Debug keep every object file consistent.
The downside is that you cannot sanitize one target and not another in the same Debug tree; that
is acceptable because Debug is for finding bugs and Release is for measuring.

### Warnings on our targets only vs warnings everywhere
`-Werror` on third-party code fails the build for warnings we cannot fix. Applying the strict set
only to `orderbook_core`, the tests, and `sanitizer_check` keeps the bar high for code in this
repo without fighting GoogleTest.

---

## 3. How to check M1

```bash
cmake --preset debug
cmake --build --preset debug -j
ctest --preset debug

cmake --preset release
cmake --build --preset release -j
ctest --preset release
```

Checked on Ubuntu 24.04.5 with CMake 3.28.3, GCC 13.3.0, and Clang 18.1.3: both compilers build
with no warnings. Debug runs 55 tests (53 unit tests plus 2 sanitizer self-checks). Release runs
the 53 unit tests.

To see a sanitizer report directly:

```bash
./build/debug/tests/sanitizer_check heap-overflow
./build/debug/tests/sanitizer_check signed-overflow
```

---

## 4. Likely interview questions

**Q1. Why are prices integer ticks and not `double`?**
`double` cannot represent most decimal fractions exactly, so `0.1 + 0.2 != 0.3` and two prices
that should be equal may not compare equal. The book will use price as a key and will match on
price-time priority, both of which need exact equality. Ticks are exact, cheap to compare, and
what exchange feeds already send.

**Q2. Why is `Price` signed if a stock price is never negative?**
Some instruments do trade below zero: spreads, and WTI crude in April 2020. `Price` can represent
those values. Whether a *limit order* may have a non-positive price is a separate rule, enforced
by `validate()`.

**Q3. Why does `parse_price` reject `"101.255"` at two decimals instead of rounding?**
A price finer than one tick is not a price this instrument can quote. Rounding would silently
change the client's order. The parser also accepts extra digits only when they are zero, so
`"101.250"` is the same price as `"101.25"`.

**Q4. Why accumulate the parsed magnitude in `uint64_t`?**
`INT64_MIN` is -2^63. Its magnitude, 2^63, does not fit in `int64_t`. If the parser stored a
signed value, it could not accept the most negative price that `format_price` can print, and the
two functions would not be inverses. The magnitude is range-checked before each `* 10 + digit`,
because overflow must not be allowed to wrap.

**Q5. Why wrap `OrderId`, `Price`, and `Quantity` in structs?**
So the compiler rejects a call that swaps price and quantity. A `using` alias would not: aliases
are the same type as the underlying integer. The struct is one integer wide, so the check is free
at runtime.

**Q6. Why is `Quantity` signed?**
Matching does `remaining -= filled`. Unsigned underflow wraps to a huge number and looks like a
valid size. Signed underflow goes negative, which is easy to detect. Incoming orders are still
rejected if quantity is not positive.

**Q7. Why does a market order store `Price{0}` instead of `std::optional<Price>`?**
Limit prices must be positive, so zero cannot be a real limit price. The sentinel keeps `Order`
at 32 bytes and avoids a branch on every price read. `Order::market` and `validate()` keep the
convention honest. The alternative, `std::optional`, is clearer in isolation and costs size and
complexity at every use.

**Q8. How do you know the sanitizers are actually on?**
`tests/sanitizer_check.cpp` contains a heap overflow and a signed overflow. The Debug CTest cases
pass only if ASan and UBSan print their specific reports. If the flags were dropped, the program
would exit 0 and those tests would fail. The unit tests themselves also run under the sanitizers,
so a real bug in `parse_price` or the types would abort the test.

**Q9. Why are warnings not applied to GoogleTest?**
We do not own that code and cannot fix its warnings. `-Werror` on it would fail the build for
reasons unrelated to this project. Our own targets are compiled with the strict set, and the
presets turn warnings into errors.

**Q10. What is deliberately not in M1?**
No order book, no matching, no message replay, no benchmarks, no Python bindings, and no CI.
Those are M2–M7. M1's job is the types and the build that later milestones can trust.
