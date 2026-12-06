//
// Created by houakib on 05/12/2026.
//

/**
 * @file DrainingQueueProcessorQueryTest.cpp
 * @brief Query tests verifying read-only state queries (such as isRunning())
 *        across idle, active, and drained processor states.
 */

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <thread>

#include <gtest/gtest.h>

#include "../Producer/QueueEvent.hpp"

import Systic.System.Concurrency.Asynchronous.Queue.DrainingQueueProcessor;

namespace Systic::System::Concurrency::Asynchronous::Queue::Test {

namespace {

using EventType = QueueEvent<64>;
using ProcessorType = DrainingQueueProcessor<EventType, 2>;

constexpr std::size_t kQueueSize = 64;

/**
 * @brief Verifies isRunning() is false initially, becomes true while a worker is
 *        actively processing, and returns to false after drainAndJoin().
 */
TEST(Query_DrainingQueueProcessor, ReportsRunningStateAcrossExecutionLifecycle) {
    std::atomic<bool> workerEntered{false};
    std::atomic<bool> releaseWorker{false};
    std::atomic<std::uint64_t> processedCount{0};

    ProcessorType processor(kQueueSize, [&](std::unique_ptr<EventType> item) {
        workerEntered.store(true, std::memory_order_release);
        while (!releaseWorker.load(std::memory_order_acquire)) {
            std::this_thread::yield();
        }
        if (item != nullptr) {
            item->markProcessed();
            processedCount.fetch_add(item->processCount(), std::memory_order_relaxed);
        }
    });

    EXPECT_FALSE(processor.isRunning());

    ASSERT_TRUE(processor.enqueue(EventType::make(1ULL)).isOk());

    while (!workerEntered.load(std::memory_order_acquire)) {
        std::this_thread::yield();
    }
    EXPECT_TRUE(processor.isRunning());

    releaseWorker.store(true, std::memory_order_release);
    processor.drainAndJoin();

    EXPECT_FALSE(processor.isRunning());
    EXPECT_EQ(processedCount.load(std::memory_order_acquire), 1ULL);
}

/**
 * @brief Verifies repeated isRunning() queries on an idle or already-drained
 *        processor are idempotent and non-destructive.
 */
TEST(Query_DrainingQueueProcessor, RepeatedQueriesAreIdempotentWhenIdle) {
    ProcessorType processor(kQueueSize, [](std::unique_ptr<EventType> item) {
        if (item != nullptr) {
            item->markProcessed();
        }
    });

    for (int i = 0; i < 5; ++i) {
        EXPECT_FALSE(processor.isRunning());
    }

    ASSERT_TRUE(processor.enqueue(EventType::make(2ULL)).isOk());
    processor.drainAndJoin();

    for (int i = 0; i < 5; ++i) {
        EXPECT_FALSE(processor.isRunning());
    }
}

} // namespace

} // namespace Systic::System::Concurrency::Asynchronous::Queue::Test