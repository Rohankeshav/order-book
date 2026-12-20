# M4 walkthrough: message replay

This document explains every file added or changed in M4, why it exists, and the trade-offs
behind it. Read it alongside the code.

**What M4 delivers:** a text message format, a parser, a replay loop that drives the matching
engine, a command-line replay tool, and a generator for synthetic message files. The committed
sample is hand-written. There is no exchange recording in this repository.

---

## 1. File by file

### `include/orderbook/message.hpp` and `src/message.cpp`
Parses a message file into `Message` values.

Grammar, one message per line, fields separated by spaces:

- `A <id> <B|S> <price_ticks> <quantity>` — add a limit order
- `C <id>` — cancel
- `M <id> <price_ticks> <quantity>` — modify
- `K <id> <B|S> <quantity>` — market order

Blank lines and `#` comments are skipped. Prices are integer ticks. A decimal such as `10.5` is
rejected, so the file cannot introduce a floating-point price. A bad line fails the whole parse
and the error names the line number. `load_messages` reads a path and then parses it.

### `include/orderbook/replay.hpp` and `src/replay.cpp`
`replay` applies messages in file order. Adds, markets, and modifies go through the matching
engine, and every trade is appended in the order it happened. A message the engine rejects
increments `rejected` and replay continues. A cancel can name an order that already filled; the
rest of the file is still meaningful.

### `tools/replay_main.cpp`
`orderbook_replay <file>` prints each trade and a one-line summary: message count, applied,
rejected, and trades.

### `tools/generate_main.cpp`
`orderbook_generate <seed> <count> <path>` writes a deterministic synthetic file. The header
records the seed and says the data is not from an exchange. The same seed and count always
produce the same file. The generator's list of live ids is only a hint for choosing cancel and
modify targets; an order may already have filled, and replay will count that cancel as rejected.

### `data/sample_messages.txt`
A short hand-written file. Its header states that source. The replay test loads this file and
checks the four trades it produces, worked by hand in the test comment.

### `tests/replay_test.cpp`
Parser acceptance, parser rejection, the sample file's trades, and a missing file.

### Build files
The library gains `message.cpp` and `replay.cpp`. The two tools are built unless
`OB_BUILD_TOOLS` is off. The test binary is given the absolute path of the sample file.

---

## 2. Design choices and alternatives

### A small text format vs a binary exchange protocol
ITCH and similar feeds are binary, sequenced, and exchange-specific. A portfolio replay needs a
format a person can read and a test can spell out. The text format is that. Prices stay in
ticks, which is how those binary feeds carry them anyway. A later milestone could add a second
loader without changing the engine.

### Generated and hand-written data, source stated
The project brief allows a public sample or a generated file, with the source stated. No public
sample is committed here. The sample says it was written by hand. The generator says it
produced synthetic data and records the seed. Nothing in the repo claims to be an exchange
recording.

### Rejected engine messages do not stop replay
A parse error is different: the file is malformed, and replay does not start. An engine
rejection is a well-formed message the book cannot apply, such as cancelling an order that
already filled. Counting it and continuing matches how a replay of a real session behaves when
a cancel races a fill.

### Replay continues to use the matching engine
The file format does not get its own matching rules. One engine means the replay and the unit
tests exercise the same code.

---

## 3. How to check M4

```bash
cmake --preset debug
cmake --build --preset debug -j
ctest --preset debug
./build/debug/orderbook_replay data/sample_messages.txt
./build/debug/orderbook_generate 1 1000 /tmp/messages.txt
./build/debug/orderbook_replay /tmp/messages.txt
```

The sample replay prints 4 trades, 9 messages, 7 applied, and 2 rejected.

Checked on Ubuntu 24.04 with Clang 18.1.3: 86 Debug tests pass.

---

## 4. Likely interview questions

**Q1. Where does the sample data come from?**
`data/sample_messages.txt` was written by hand for this repository. `orderbook_generate` writes
synthetic files from a seed. Neither is an exchange recording, and both files say so.

**Q2. Why are prices in the file integer ticks?**
So parsing never goes through floating point. The engine's `Price` is already ticks. A decimal
in the file is a parse error.

**Q3. What happens if one line is malformed?**
The parser rejects the whole file and reports the line number. Replay does not run on a partial
parse.

**Q4. What happens if a cancel names an order that already filled?**
The engine returns `UnknownOrderId`. Replay counts that as rejected and continues with the next
line.

**Q5. In what order are trades printed?**
File order of messages, and within one message the order the engine matched. Replay appends
each submit's trades to one list.

**Q6. Why is the generator deterministic?**
`std::mt19937_64` is seeded with the seed argument. The same seed and count produce the same
file, so a replay result can be reproduced.

**Q7. Does the generator know which orders are still resting?**
Only approximately. It remembers ids it added and removes an id when it writes a cancel. It
does not simulate fills, so a later cancel or modify may be rejected. Replay's rejected count
is the check.

**Q8. Why not parse directly into engine calls?**
Parsing produces `Message` values first. Tests can check the parse without running the engine,
and another driver could consume the same messages.
