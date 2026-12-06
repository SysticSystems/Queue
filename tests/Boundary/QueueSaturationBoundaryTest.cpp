/**
 * @file QueueSaturationBoundaryTest.cpp
 * @brief Boundary tests for queue saturation (QueueEnqueueStatus::QueueFull)
 *        under held worker callbacks and clean drain after release.
 */

#include <atomic>
#include <chrono>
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
using Queue::QueueEnqueueResult;
using Queue::QueueEnqueueStatus;

constexpr std::size_t kQueueSize = 64;

/**
 * @brief Blocks workers inside the callback so producer enqueues saturate the
 *        queue and return QueueFull, then releases workers and verifies full drain.
 */
TEST(Boundary_QueueSaturation, ReturnsQueueFullWhenSaturatedAndDrainsCleanly) {
    std::atomic<bool> holdWorkers{true};
    std::atomic<std::uint64_t> activeWorkers{0};
    std::atomic<std::uint64_t> processedCount{0};

    ProcessorType processor(kQueueSize, [&](std::unique_ptr<EventType> item) {
        activeWorkers.fetch_add(1, std::memory_order_acq_rel);
        while (holdWorkers.load(std::memory_order_acquire)) {
            std::this_thread::yield();
        }
        if (item != nullptr) {
            item->markProcessed();
            processedCount.fetch_add(item->processCount(), std::memory_order_relaxed);
        }
        activeWorkers.fetch_sub(1, std::memory_order_acq_rel);
    });

    std::uint64_t enqueuedOk = 0;
    std::uint64_t queueFullCount = 0;

    // Push well past kQueueSize while workers are held so saturation is reached.
    constexpr std::uint64_t kAttemptCount = kQueueSize * 4;
    for (std::uint64_t i = 0; i < kAttemptCount; ++i) {
        const QueueEnqueueResult res = processor.enqueue(EventType::make(i));
        if (res.isOk()) {
            ++enqueuedOk;
        } else if (res.status == QueueEnqueueStatus::QueueFull) {
            ++queueFullCount;
        } else
        {
            ASSERT_TRUE(false) << "Unexpected enqueue result: status="
            << static_cast<int>(res.status)
            << ", workerAcquired=" << static_cast<int>(res.workerAcquisitionResult.status);
        }
    }

    EXPECT_GT(enqueuedOk, 0ULL);
    EXPECT_GT(queueFullCount, 0ULL);
    EXPECT_EQ(enqueuedOk + queueFullCount, kAttemptCount);

    // Release held workers and wait until all accepted items finish draining.
    holdWorkers.store(false, std::memory_order_release);
    processor.drainAndJoin();

    EXPECT_FALSE(processor.isRunning());
    EXPECT_EQ(activeWorkers.load(std::memory_order_acquire), 0ULL);
    EXPECT_EQ(processedCount.load(std::memory_order_acquire), enqueuedOk);
}

/**
 * @brief Verifies that after draining a saturated queue, subsequent enqueues
 *        succeed again once workers return to idle.
 */
TEST(Boundary_QueueSaturation, RecoversAfterDrainAndAcceptsNewItems) {
    std::atomic<bool> holdWorkers{true};
    std::atomic<std::uint64_t> processedCount{0};

    ProcessorType processor(kQueueSize, [&](std::unique_ptr<EventType> item) {
        while (holdWorkers.load(std::memory_order_acquire)) {
            std::this_thread::yield();
        }
        if (item != nullptr) {
            item->markProcessed();
            processedCount.fetch_add(item->processCount(), std::memory_order_relaxed);
        }
    });

    bool observedFull = false;
    std::uint64_t firstBatchAccepted = 0;
    for (std::uint64_t i = 0; i < kQueueSize * 2; ++i) {
        const QueueEnqueueResult res = processor.enqueue(EventType::make(i));
        if (res.isOk()) {
            ++firstBatchAccepted;
        } else if (res.status == QueueEnqueueStatus::QueueFull) {
            observedFull = true;
        }
    }

    EXPECT_TRUE(observedFull);

    holdWorkers.store(false, std::memory_order_release);
    processor.drainAndJoin();
    EXPECT_EQ(processedCount.load(std::memory_order_acquire), firstBatchAccepted);

    // Enqueue a post-drain item without holding workers.
    const QueueEnqueueResult postDrainRes = processor.enqueue(EventType::make(999ULL));
    EXPECT_TRUE(postDrainRes.isOk());
    EXPECT_EQ(postDrainRes.status, QueueEnqueueStatus::Enqueued);

    processor.drainAndJoin();
    EXPECT_EQ(processedCount.load(std::memory_order_acquire), firstBatchAccepted + 1ULL);
}

} // namespace

} // namespace Systic::System::Concurrency::Asynchronous::Queue::Test