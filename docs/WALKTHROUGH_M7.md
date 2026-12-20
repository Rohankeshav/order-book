# M7 walkthrough: Python bindings, CI, and interview notes

This document explains every file added or changed in M7, why it exists, and the trade-offs
behind it. Read it alongside the code.

**What M7 delivers:** a pybind11 module so Python can submit, cancel, modify, and replay; CI
that builds Debug with sanitizers, runs the Python smoke test, and builds Release; a README
that already holds the M6 measurements; and interview notes whose bullets use only those
measurements.

---

## 1. File by file

### `python/bindings.cpp`
The module is named `orderbook`. `MatchingEngine` is exposed with `submit_limit`,
`submit_market`, `cancel`, `modify`, `best_bid`, `best_ask`, and `order_count`. Prices are
integer ticks. A submit returns a dict: accepted, error, trades, unfilled, rested. Each trade
dict uses `price_ticks`, not a float. `replay_file` loads a message file and returns the trades
plus applied and rejected counts. A bad side string raises `ValueError` via
`std::invalid_argument`. A bad file raises `RuntimeError`.

### `python/CMakeLists.txt`
Fetches pybind11 v2.13.6 and checks its SHA-256. The extension is named `orderbook`.

### `python/test_bindings.py`
Two checks: a partial fill reports the resting price in ticks, and the sample file replay
returns 4 trades, 7 applied, and 2 rejected.

### `CMakeLists.txt`
`OB_BUILD_PYTHON` defaults off. The debug preset turns it on. `orderbook_core` is built with
position-independent code because the Python module is a shared library.

### `.github/workflows/ci.yml`
- Debug job: install `python3-dev`, build the debug preset, run the tests under sanitizers,
  then build a Release Python module and run `python/test_bindings.py`.
- Release job: build the release preset and run its tests.

The Python smoke test uses a Release module. A Debug module is linked with sanitizers, and
importing it from Python needs the sanitizer runtime preloaded. The Release module imports
directly.

### `docs/INTERVIEW_PREP.md`
Resume bullets and demo commands. The bullets repeat the README measurements and name the
compiler, flags, and hardware.

### `README.md`
Status updated to M7. The results table is the M6 table. Quick start includes the Python test.

---

## 2. Design choices and alternatives

### Dicts at the Python boundary vs wrapping every C++ type
A dict is enough for a caller that wants trades and the best prices. Wrapping `Price`, `Order`,
and `Trade` as Python classes would be closer to the C++ API and more code to keep in sync.
The binding stays thin on purpose.

### Ticks in Python too
Returning a float price would undo the reason prices are ticks in C++. Python sees
`price_ticks`.

### pybind11 vs a hand-written C API
pybind11 handles argument conversion and exception translation. The cost is a dependency,
pinned by tarball hash like GoogleTest and Google Benchmark.

### Python smoke test outside the sanitizer build
Importing a sanitizer-instrumented extension from CPython requires preloading the sanitizer
runtime. The CI smoke test builds a Release module so the check is about the binding, not
about loader flags. The C++ tests still run under sanitizers in the Debug job.

### Interview bullets copy the measured runs
The brief says resume bullets use only measured numbers. The two runs are both listed, because
reporting only the faster run would overstate the result.

---

## 3. How to check M7

```bash
cmake --preset debug
cmake --build --preset debug -j
ctest --preset debug

cmake -S . -B build/python -DCMAKE_BUILD_TYPE=Release -DOB_BUILD_PYTHON=ON -DOB_BUILD_TESTS=OFF
cmake --build build/python -j
ORDERBOOK_MODULE_DIR=build/python/python ORDERBOOK_SAMPLE=data/sample_messages.txt \
  python3 python/test_bindings.py
```

The Release Python smoke test passed on Ubuntu 24.04 with Python 3.12.3. The Debug C++ suite
passed 89 tests.

A Debug build of the module needs the sanitizer runtime preloaded before `import orderbook`.

---

## 4. Likely interview questions

**Q1. What can Python do?**
Create a matching engine, submit limit and market orders, cancel, modify, read best bid and
best ask, and replay a message file.

**Q2. Why do the bindings use integer ticks?**
So Python cannot introduce a floating-point price. The C++ engine never sees a `double` price.

**Q3. Why is the core library built with PIC?**
The Python module is a shared object. It links the core library, and a shared object needs
position-independent code.

**Q4. Why does the Debug module fail to import from plain Python?**
The Debug build links UndefinedBehaviorSanitizer and AddressSanitizer. CPython did not load
those runtimes, so the import fails on a sanitizer symbol. Preloading the runtime fixes it.
The documented smoke test uses a Release build.

**Q5. What does CI run?**
Debug configure, build, and tests, which include sanitizers; the Release Python smoke test;
and a Release build and test run.

**Q6. Where do the resume numbers come from?**
The two `orderbook_bench` runs in the README. `INTERVIEW_PREP.md` repeats those figures and
does not add new ones.

**Q7. Why pin pybind11 by hash?**
So every build compiles the same binding library, and a changed download fails configure.

**Q8. What would you add next?**
A second loader for a public binary feed, once a sample with a clear license is chosen. The
engine and the replay loop would stay as they are.
