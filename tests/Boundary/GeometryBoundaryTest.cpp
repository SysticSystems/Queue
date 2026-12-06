//
// Created by houakib on 05/12/2026.
//

/**
 * @file GeometryBoundaryTest.cpp
 * @brief Boundary tests for SlotThreadSafe geometry rules (power-of-2 and
 *        capacity >= 64) and single-worker processor instantiation.
 */

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>

#include <gtest/gtest.h>

#include "../Producer/QueueEvent.hpp"

import Systic.System.Concurrency.Asynchronous.Queue.DrainingQueueProcessor;

namespace Systic::System::Concurrency::Asynchronous::Queue::Test {

namespace {

using EventType = QueueEvent<64>;
using Processor4Workers = DrainingQueueProcessor<EventType, 4>;
using Processor1Worker = DrainingQueueProcessor<EventType, 1>;
using Queue::QueueEnqueueResult;
using Queue::QueueEnqueueStatus;

/**
 * @brief Sizes below 64 (even when powers of 2) violate SlotThreadSafe geometry.
 */
TEST(Boundary_Geometry, RejectsQueueSizesBelow64) {
    auto noopCallback = [](std::unique_ptr<EventType>) {};

    EXPECT_THROW((void)Processor4Workers(0, noopCallback), std::invalid_argument);
    EXPECT_THROW((void)Processor4Workers(1, noopCallback), std::invalid_argument);
    EXPECT_THROW((void)Processor4Workers(16, noopCallback), std::invalid_argument);
    EXPECT_THROW((void)Processor4Workers(32, noopCallback), std::invalid_argument);
}

/**
 * @brief Non-power-of-two sizes at or above 64 violate SlotThreadSafe geometry.
 */
TEST(Boundary_Geometry, RejectsNonPowerOfTwoQueueSizes) {
    auto noopCallback = [](std::unique_ptr<EventType>) {};

    EXPECT_THROW((void)Processor4Workers(63, noopCallback), std::invalid_argument);
    EXPECT_THROW((void)Processor4Workers(65, noopCallback), std::invalid_argument);
    EXPECT_THROW((void)Processor4Workers(100, noopCallback), std::invalid_argument);
    EXPECT_THROW((void)Processor4Workers(192, noopCallback), std::invalid_argument);
}

/**
 * @brief Minimum valid geometry (size 64) with a single worker (T_MaxWorkers = 1)
 *        constructs cleanly, processes items, and drains without error.
 */
TEST(Boundary_Geometry, MinimumValidGeometryWithSingleWorker) {
    constexpr std::size_t kMinQueueSize = 64;
    std::atomic<std::uint64_t> processed{0};

    Processor1Worker processor(kMinQueueSize, [&processed](std::unique_ptr<EventType> item) {
        if (item != nullptr) {
            item->markProcessed();
            processed.fetch_add(item->processCount(), std::memory_order_relaxed);
        }
    });

    EXPECT_FALSE(processor.isRunning());

    const QueueEnqueueResult res = processor.enqueue(EventType::make(7ULL));
    EXPECT_TRUE(res.isOk());
    EXPECT_EQ(res.status, QueueEnqueueStatus::Enqueued);

    processor.drainAndJoin();
    EXPECT_FALSE(processor.isRunning());
    EXPECT_EQ(processed.load(std::memory_order_acquire), 1ULL);
}

} // namespace

} // namespace Systic::System::Concurrency::Asynchronous::Queue::Test