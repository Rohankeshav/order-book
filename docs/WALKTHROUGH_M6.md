# M6 walkthrough: benchmarks

This document explains every file added or changed in M6, why it exists, and the trade-offs
behind it. Read it alongside the code.

**What M6 delivers:** a Release benchmark that reports messages per second, p50 and p99
per-message latency, and memory per resting order, compared with a naive `std::map` engine.
The numbers in the README are from real runs on the machine named there.

---

## 1. File by file

### `bench/naive_engine.hpp`
The baseline. Each side is a `std::map` from price to a `std::vector` of orders. Cancel and id
lookup scan every resting order. Matching uses the same rules as `MatchingEngine`. A test checks
that both engines emit the same trades on a generated workload, so a speed difference is not
caused by different behaviour.

### `bench/workload.hpp`
Builds  the in-memory message list used by the benchmarks: seed 1, a mix of adds, markets,
cancels, and modifies, prices in ticks. `apply` sends one message to either engine.

### `bench/bench_main.cpp`
- Google Benchmark times a full replay of 100,000 messages and reports items per second.
- A separate loop times each message with `steady_clock` and prints p50 and p99. Those samples
  include the cost of reading the clock twice per message.
- Memory: rest 50,000 bids that cannot match, read `VmRSS` before and after, divide the growth
  by 50,000. The figure includes allocator and container overhead.

### `bench/CMakeLists.txt`
Fetches Google Benchmark v1.9.1 and checks its SHA-256. Benchmarks are off unless
`OB_BUILD_BENCHMARKS` is on. The `release` preset turns them on.

### `tests/naive_agree_test.cpp`
Checks that the naive engine and `MatchingEngine` agree on 5,000 generated messages.

### `CMakePresets.json`
The release preset builds the benchmarks. The debug preset does not: sanitizer timings are not
the numbers this milestone reports.

---

## 2. Design choices and alternatives

### Google Benchmark for throughput, a manual loop for percentiles
Google Benchmark is the project's stated tool, and its items-per-second figure is the throughput
number. It does not, by default, report the distribution of single-message latency. The manual
loop records one sample per message so p50 and p99 can be computed. Both are reported, and the
manual loop is labelled as including clock overhead.

### Naive baseline uses the same rules
A baseline that matched differently would not be a fair comparison. The agreement test is there
to keep the baseline honest.

### RSS divided by resting orders
`sizeof` of one order understates the book: each order also sits in a list node, a map node, and
a hash-index entry. The RSS growth after resting a known count includes that overhead. It is a
process-level measurement, so it can move with the allocator. The README reports the value from
the runs that were actually taken.

### No Python comparison in this milestone
The brief says to compare with Python if useful. Python bindings arrive in M7. A Python
measurement belongs after those bindings exist, and none is reported here.

---

## 3. How to check M6

```bash
cmake --preset release
cmake --build --preset release -j
./build/release/bench/orderbook_bench --benchmark_min_time=0.5s
```

The measured results, compiler, flags, and hardware are in the README.

---

## 4. Likely interview questions

**Q1. What workload do the benchmarks replay?**
100,000 messages generated in memory from seed 1: mostly limit adds, plus markets, cancels, and
modifies, with prices from 9900 to 10100 ticks.

**Q2. Why is there a naive `std::map` engine?**
To show what the indexed book buys. The naive version scans on cancel and stores each price
level in a vector. The agreement test checks that it still matches the same way.

**Q3. Why report both Google Benchmark throughput and a separate messages/sec?**
The Google Benchmark figure times the whole replay. The latency loop times every message and
therefore includes clock overhead, so its messages/sec is lower. Both numbers are printed by
the same binary.

**Q4. What do p50 and p99 include?**
The time from just before `apply` to just after, measured with `steady_clock`. That includes
the two clock reads.

**Q5. How was memory per resting order measured?**
Resident set size before and after resting 50,000 bids, divided by 50,000. It is not
`sizeof(RestingOrder)`.

**Q6. Why run this in Release?**
Debug builds use sanitizers, which change both speed and memory. The release preset uses
`-O3 -DNDEBUG` and turns sanitizers off.

**Q7. Why did two runs print different throughput?**
The machine is shared, and the benchmark is short. The README shows both runs rather than
picking the higher number.

**Q8. Does the naive engine use a hash index?**
No. Finding an id scans every price level. That is the main cost the baseline is meant to show.
