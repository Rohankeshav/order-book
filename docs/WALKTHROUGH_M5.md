# M5 walkthrough: property tests against a reference model

This document explains every file added or changed in M5, why it exists, and the trade-offs
behind it. Read it alongside the code.

**What M5 delivers:** a slow reference engine that a reader can check by eye, randomized tests
that compare it with the real engine after every operation, and a GitHub Actions job that builds
Debug with sanitizers and runs the tests.

---

## 1. File by file

### `tests/reference_engine.hpp`
`ReferenceEngine` keeps every resting order in one `std::vector`. To find the next order to
fill, it scans the vector for the best price on the opposite side, and among equal prices the
smallest arrival sequence. There is no map, no list, and no id index.

It implements the same rules as `MatchingEngine`: validation, duplicate ids, price-time
matching, trade price equal to the resting price, limit remainders rest, market remainders do
not, and the same modify rule (a size decrease at the same price keeps priority; anything else
is cancel and resubmit).

`resting_by_id` returns resting orders sorted by id, so the comparison does not depend on the
order a container happens to store them in.

### `tests/property_test.cpp`
`RandomSessionsMatchTheReferenceModel` runs five fixed seeds, 2000 steps each. Each step picks
an add, a market order, a cancel, a modify, or a duplicate submit. After every step the test
checks that both engines returned the same error, the same trades, and the same resting orders.
The seed and step are printed on failure, so the run can be repeated.

`ReferenceAndEngineAgreeOnTheSampleReplay` replays `data/sample_messages.txt` through both
engines and compares after every message.

### `.github/workflows/ci.yml`
On pushes to `main` and on pull requests, the workflow configures the `debug` preset, builds,
and runs `ctest`. That preset turns on AddressSanitizer and UndefinedBehaviorSanitizer, so the
property test and the unit tests run under both.

### `tests/CMakeLists.txt`
`property_test.cpp` is added to the test binary.

---

## 2. Design choices and alternatives

### A second implementation vs more hand-written cases
Hand-written tests check the cases the author thought of. A reference model checks the rules.
If the real engine's map or list handling is wrong, the random session diverges from the scan,
usually within a few dozen steps. The reference is allowed to be slow because it only runs in
tests.

### Same rules, different structure
The reference copies the engine's rules on purpose. It does not copy the engine's structure.
A bug in priority, partial fills, or modify shows up as a disagreement. A shared bug in the
rules themselves would not; that is why the hand-written M2 and M3 tests still exist.

### Fixed seeds
Random tests that change every run are hard to debug. The seeds are constants. A failure prints
the seed and the step.

### Compare after every step
Comparing only at the end can hide a divergence that a later cancel happens to erase. Checking
the resting set and the trades after each operation catches the first bad step.

### Sanitizers in CI
The property test allocates and erases constantly. Running it under ASan and UBSan in CI means
a memory error or undefined behaviour fails the pull request, not only a local Debug build.

---

## 3. How to check M5

```bash
cmake --preset debug
cmake --build --preset debug -j
ctest --preset debug
```

Checked on Ubuntu 24.04 with Clang 18.1.3 and GCC 13.3.0: 88 Debug tests pass, including the
property tests, under ASan and UBSan.

---

## 4. Likely interview questions

**Q1. What does the reference model do differently?**
It stores orders in a vector and finds the next fill by scanning. The real engine uses price
maps, per-price lists, and an id index. Both are supposed to obey the same matching rules.

**Q2. What is compared?**
After every operation: the error, the trades, and the set of resting orders with their prices
and open quantities.

**Q3. Why fixed seeds?**
So a failing sequence can be replayed. The test prints the seed and the step.

**Q4. Could both implementations share the same bug?**
Yes, if both encoded the same wrong rule. The hand-written tests and the worked sample replay
are the check on the rules. The property test is the check that the fast structures implement
those rules.

**Q5. Why is the reference allowed to be O(n) per fill?**
It runs only in tests, on a few thousand operations. Clarity matters more than speed there.

**Q6. What does CI run?**
The Debug preset: warnings as errors, ASan, UBSan, and the full test suite including the
property tests and the sanitizer self-checks.

**Q7. How many random operations are checked?**
Five seeds times 2000 steps, plus the sample file message by message.

**Q8. What happens on the first mismatch?**
The test records the failure with the seed and step and stops that session, so the log shows
the first divergence rather than a cascade.
