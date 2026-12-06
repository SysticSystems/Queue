//
// Created by houakib on 05/12/2026.
//

/**
 * @file DrainingQueueProcessorStressTest.cpp
 * @brief Stress tests retaining owned unique_ptr<EventType> instances until
 *        after drainAndJoin() so post-drain invariants can be verified directly.
 */

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

#include <gtest/gtest.h>

#include "../Producer/QueueEvent.hpp"

import Systic.System.Concurrency.Asynchronous.Queue.DrainingQueueProcessor;

namespace Systic::System::Concurrency::Asynchronous::Queue::Test {

namespace {

using EventType = QueueEvent<64>;
using ProcessorType = DrainingQueueProcessor<EventType, 4>;
using Queue::QueueEnqueueResult;

constexpr std::size_t kQueueSize = 16384; // Power of 2 >= 64
constexpr std::size_t kEventCount = 10000;

/**
 * @brief Enqueues a large batch into a large queue, keeps owned unique_ptr
 *        events alive through worker execution until after drainAndJoin(), and
 *        verifies every event is accounted for and processed once.
 */
TEST(Stress_DrainingQueueProcessor, LargeBatchRetainsOwnedEventsUntilPostDrain) {
    std::vector<std::unique_ptr<EventType>> retainedEvents;
    retainedEvents.reserve(kEventCount);
    std::mutex retainedMutex;
    std::atomic<std::uint64_t> acceptedCount{0};

    ProcessorType processor(kQueueSize, [&](std::unique_ptr<EventType> item) {
        if (item == nullptr) {
            return;
        }
        item->markProcessed();
        std::lock_guard<std::mutex> lock(retainedMutex);
        retainedEvents.push_back(std::move(item));
    });

    for (std::size_t i = 0; i < kEventCount; ++i) {
        const QueueEnqueueResult res = processor.enqueue(EventType::make(static_cast<std::uint64_t>(i)));
        if (res.isOk()) {
            acceptedCount.fetch_add(1, std::memory_order_relaxed);
        }
    }

    // Sync point: wait for all workers to finish draining queued work.
    processor.drainAndJoin();

    EXPECT_FALSE(processor.isRunning());
    EXPECT_EQ(acceptedCount.load(std::memory_order_acquire), kEventCount);
    EXPECT_EQ(retainedEvents.size(), acceptedCount.load(std::memory_order_acquire));

    std::uint64_t totalProcessed = 0;
    for (const auto& ev : retainedEvents) {
        ASSERT_NE(ev, nullptr);
        EXPECT_EQ(ev->processCount(), 1ULL);
        totalProcessed += ev->processCount();
    }

    EXPECT_EQ(totalProcessed, kEventCount);
}

/**
 * @brief Repeats large-batch enqueue + drainAndJoin cycles while retaining
 *        owned unique_ptr events across each cycle before final verification.
 */
TEST(Stress_DrainingQueueProcessor, RepeatedLargeBatchDrainCycles) {
    constexpr std::size_t kCycles = 10;
    constexpr std::size_t kPerCycle = 2000;

    std::vector<std::unique_ptr<EventType>> allRetained;
    allRetained.reserve(kCycles * kPerCycle);
    std::mutex retainedMutex;
    std::atomic<std::uint64_t> totalAccepted{0};

    ProcessorType processor(kQueueSize, [&](std::unique_ptr<EventType> item) {
        if (item == nullptr) {
            return;
        }
        item->markProcessed();
        std::lock_guard<std::mutex> lock(retainedMutex);
        allRetained.push_back(std::move(item));
    });

    for (std::size_t cycle = 0; cycle < kCycles; ++cycle) {
        for (std::size_t i = 0; i < kPerCycle; ++i) {
            const std::uint64_t id = (static_cast<std::uint64_t>(cycle) << 32) | i;
            const QueueEnqueueResult res = processor.enqueue(EventType::make(id));
            if (res.isOk()) {
                totalAccepted.fetch_add(1, std::memory_order_relaxed);
            }
        }
        processor.drainAndJoin();
        EXPECT_FALSE(processor.isRunning());
    }

    EXPECT_EQ(totalAccepted.load(std::memory_order_acquire), kCycles * kPerCycle);
    EXPECT_EQ(allRetained.size(), totalAccepted.load(std::memory_order_acquire));

    for (const auto& ev : allRetained) {
        ASSERT_NE(ev, nullptr);
        EXPECT_EQ(ev->processCount(), 1ULL);
    }
}

} // namespace

} // namespace Systic::System::Concurrency::Asynchronous::Queue::Test