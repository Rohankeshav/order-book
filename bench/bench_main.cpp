// Benchmarks for the matching engine and the naive std::map baseline.
//
// Google Benchmark reports throughput. A separate timed loop records one
// steady_clock sample per message and prints p50 and p99. Memory per resting
// order is the growth in resident set size after resting a known number of
// orders that do not match, divided by that number.
//
// Run the Release build. A sanitizer build measures the sanitizer, not the book.

#include <benchmark/benchmark.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "naive_engine.hpp"
#include "orderbook/matching.hpp"
#include "workload.hpp"

namespace {

constexpr int kWorkloadSize = 100000;
constexpr std::uint64_t kSeed = 1;

const std::vector<orderbook::Message>& workload() {
    static const std::vector<orderbook::Message> messages =
        orderbook::bench::make_workload(kSeed, kWorkloadSize);
    return messages;
}

template <typename Engine>
void run_engine(benchmark::State& state) {
    const auto& messages = workload();
    for (auto _ : state) {
        Engine engine;
        for (const orderbook::Message& message : messages) {
            orderbook::bench::apply(engine, message);
        }
        benchmark::DoNotOptimize(engine);
    }
    state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(messages.size()));
}

void BM_MatchingEngine(benchmark::State& state) {
    run_engine<orderbook::MatchingEngine>(state);
}
void BM_NaiveEngine(benchmark::State& state) {
    run_engine<orderbook::bench::NaiveEngine>(state);
}

BENCHMARK(BM_MatchingEngine)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_NaiveEngine)->Unit(benchmark::kMillisecond);

std::int64_t percentile_ns(std::vector<std::int64_t>& samples, double fraction) {
    const auto index = static_cast<std::size_t>(fraction * static_cast<double>(samples.size() - 1));
    std::nth_element(samples.begin(), samples.begin() + static_cast<std::ptrdiff_t>(index),
                     samples.end());
    return samples[index];
}

template <typename Engine>
void report_latency(const char* name) {
    const auto& messages = workload();
    Engine engine;
    // Warm the book so the timed pass is not dominated by an empty start.
    for (int i = 0; i < 1000; ++i) {
        orderbook::bench::apply(engine, messages[static_cast<std::size_t>(i)]);
    }

    std::vector<std::int64_t> samples;
    samples.reserve(messages.size());
    const auto all_start = std::chrono::steady_clock::now();
    for (const orderbook::Message& message : messages) {
        const auto start = std::chrono::steady_clock::now();
        orderbook::bench::apply(engine, message);
        const auto end = std::chrono::steady_clock::now();
        samples.push_back(
            std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count());
    }
    const auto all_end = std::chrono::steady_clock::now();
    const double seconds = std::chrono::duration<double>(all_end - all_start).count();
    const double per_sec = static_cast<double>(messages.size()) / seconds;

    const std::int64_t p50 = percentile_ns(samples, 0.50);
    const std::int64_t p99 = percentile_ns(samples, 0.99);
    std::cout << name << " latency: p50 " << p50 << " ns, p99 " << p99 << " ns, " << per_sec
              << " messages/sec over " << messages.size() << " messages\n";
}

// Resident set size in kilobytes, from /proc/self/status. Returns -1 if the
// file cannot be read.
long rss_kb() {
    std::ifstream in("/proc/self/status");
    std::string key;
    while (in >> key) {
        if (key == "VmRSS:") {
            long value = 0;
            in >> value;
            return value;
        }
        std::string rest;
        std::getline(in, rest);
    }
    return -1;
}

void report_memory() {
    constexpr int kOrders = 50000;
    const long before = rss_kb();
    orderbook::MatchingEngine engine;
    // Bids only, prices far from each other side, so nothing matches and every
    // order stays on the book.
    for (int i = 0; i < kOrders; ++i) {
        const orderbook::SubmitResult result = engine.submit(orderbook::Order::limit(
            orderbook::OrderId{static_cast<std::uint64_t>(i + 1)}, orderbook::Side::Buy,
            orderbook::Price{10000 + (i % 50)}, orderbook::Quantity{1}));
        (void)result;
    }
    const long after = rss_kb();
    if (before < 0 || after < 0) {
        std::cout << "memory: VmRSS unavailable\n";
        return;
    }
    const double bytes_per_order =
        static_cast<double>(after - before) * 1024.0 / static_cast<double>(kOrders);
    std::cout << "memory: MatchingEngine RSS grew " << (after - before) << " kB for " << kOrders
              << " resting orders, " << bytes_per_order << " bytes/order (includes allocator and "
              << "container overhead; resting count " << engine.book().order_count() << ")\n";
}

}  // namespace

int main(int argc, char** argv) {
    benchmark::Initialize(&argc, argv);
    if (benchmark::ReportUnrecognizedArguments(argc, argv)) {
        return 1;
    }
    benchmark::RunSpecifiedBenchmarks();
    benchmark::Shutdown();

    report_latency<orderbook::MatchingEngine>("MatchingEngine");
    report_latency<orderbook::bench::NaiveEngine>("NaiveEngine");
    report_memory();
    return 0;
}
