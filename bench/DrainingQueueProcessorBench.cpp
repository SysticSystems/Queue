//
// Created by houakib on 06/12/2026.
//

/**
 * @file DrainingQueueProcessorFullProcessing1MBench.cpp
 * @brief End-to-end 1,000,000-item throughput benchmark covering enqueue(),
 *        worker draining, user callback execution, and drainAndJoin().
 */

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include <benchmark/benchmark.h>

#include "../tests/Producer/QueueEvent.hpp"

import Systic.System.Concurrency.Asynchronous.Queue.DrainingQueueProcessor;

namespace {

using Systic::System::Concurrency::Asynchronous::Queue::DrainingQueueProcessor;
using Systic::System::Concurrency::Asynchronous::Queue::QueueEnqueueResult;
using Systic::System::Concurrency::Asynchronous::Queue::Test::QueueEvent;

constexpr std::size_t kBatchSize = 1'000'000;
using EventType = QueueEvent<64>;

template <std::size_t QueueCapacity, std::size_t MaxWorkers>
void BM_FullProcessing1M(benchmark::State& state) {
    using ProcessorType = DrainingQueueProcessor<EventType, MaxWorkers>;

    static_assert(QueueCapacity >= 64 && (QueueCapacity & (QueueCapacity - 1)) == 0,
                  "QueueCapacity must be a power of 2 >= 64");

    std::uint64_t totalProcessedAcrossIters = 0;

    for (auto _ : state) {
        state.PauseTiming();

        std::vector<std::unique_ptr<EventType>> events(kBatchSize);
        for (std::size_t i = 0; i < kBatchSize; ++i) {
            events[i] = EventType::make(static_cast<std::uint64_t>(i));
        }

        std::vector<std::uint8_t> processedFlags(kBatchSize, 0);
        auto* rawFlags = processedFlags.data();

        ProcessorType processor(QueueCapacity, [rawFlags](std::unique_ptr<EventType> item) {
            if (item != nullptr) {
                const std::size_t idx = static_cast<std::size_t>(item->id());
                item->markProcessed();
                if (idx < kBatchSize) {
                    rawFlags[idx] = 1;
                }
            }
        });

        const auto start = std::chrono::steady_clock::now();
        state.ResumeTiming();

        for (std::size_t i = 0; i < kBatchSize; ++i) {
            QueueEnqueueResult res = processor.enqueue(std::move(events[i]));
            benchmark::DoNotOptimize(res);
        }
        processor.drainAndJoin();

        state.PauseTiming();
        const auto end = std::chrono::steady_clock::now();

        const double elapsedSec =
            std::chrono::duration<double>(end - start).count();
        state.SetIterationTime(elapsedSec);

        std::uint64_t iterProcessed = 0;
        for (const std::uint8_t done : processedFlags) {
            if (done != 0) {
                ++iterProcessed;
            }
        }

        benchmark::DoNotOptimize(processedFlags.data());
        benchmark::DoNotOptimize(iterProcessed);
        totalProcessedAcrossIters += iterProcessed;

        state.ResumeTiming();
    }

    state.SetItemsProcessed(static_cast<std::int64_t>(totalProcessedAcrossIters));
    state.counters["processed_items"] = static_cast<double>(totalProcessedAcrossIters);
}

BENCHMARK(BM_FullProcessing1M<1048576, 1>)->MinTime(1.0)->UseManualTime()->UseRealTime();
BENCHMARK(BM_FullProcessing1M<1048576, 2>)->MinTime(1.0)->UseManualTime()->UseRealTime();
BENCHMARK(BM_FullProcessing1M<1048576, 4>)->MinTime(1.0)->UseManualTime()->UseRealTime();
BENCHMARK(BM_FullProcessing1M<1048576, 8>)->MinTime(1.0)->UseManualTime()->UseRealTime();

} // namespace

BENCHMARK_MAIN();