//
// Created by houakib on 05/12/2026.
//

/**
 * @file DrainingQueueProcessorContractTest.cpp
 * @brief Contract tests for DrainingQueueProcessor template parameters,
 *        member types/signatures, and basic enqueue/drain contract invariants.
 */

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <type_traits>

#include <gtest/gtest.h>

#include "../Producer/QueueEvent.hpp"

import Systic.System.Concurrency.Asynchronous.Queue.DrainingQueueProcessor;

namespace Systic::System::Concurrency::Asynchronous::Queue::Test {

namespace {

using Event64 = QueueEvent<64>;
using Event256 = QueueEvent<256>;
using Processor64x4 = DrainingQueueProcessor<Event64, 4>;
using Processor256x2 = DrainingQueueProcessor<Event256, 2>;
using Queue::QueueEnqueueResult;
using Queue::QueueEnqueueStatus;

// Type and non-copyable/non-movable contract invariants
static_assert(!std::is_copy_constructible_v<Processor64x4>);
static_assert(!std::is_copy_assignable_v<Processor64x4>);
static_assert(!std::is_move_constructible_v<Processor64x4>);
static_assert(!std::is_move_assignable_v<Processor64x4>);
static_assert(!std::is_same_v<Processor64x4, Processor256x2>);

/**
 * @brief Verifies basic enqueue -> callback -> drainAndJoin contract
 *        using QueueEvent<T_Size> and inspects acquired worker status.
 */
TEST(Contract_DrainingQueueProcessor, EnqueueAndDrainContract) {
    constexpr std::size_t kQueueSize = 64; // Must be power of 2 and >= 64
    std::atomic<std::uint64_t> totalProcessed{0};

    Processor64x4 processor(kQueueSize, [&totalProcessed](std::unique_ptr<Event64> event) {
        if (event != nullptr) {
            event->markProcessed();
            totalProcessed.fetch_add(event->processCount(), std::memory_order_relaxed);
        }
    });

    EXPECT_FALSE(processor.isRunning());

    auto event = Event64::make(1ULL);
    ASSERT_NE(event, nullptr);
    EXPECT_EQ(event->constructionCount(), 1ULL);
    EXPECT_EQ(event->processCount(), 0ULL);

    const QueueEnqueueResult res = processor.enqueue(std::move(event));
    EXPECT_TRUE(res.isOk());
    EXPECT_TRUE(static_cast<bool>(res));
    EXPECT_EQ(res.status, QueueEnqueueStatus::Enqueued);
    EXPECT_TRUE(res.workerAcquisitionResult.acquired());

    processor.drainAndJoin();

    EXPECT_FALSE(processor.isRunning());
    EXPECT_EQ(totalProcessed.load(std::memory_order_acquire), 1ULL);
}

/**
 * @brief Verifies distinct QueueEvent<T_Size> payload types instantiate
 *        independent DrainingQueueProcessor contracts cleanly.
 */
TEST(Contract_DrainingQueueProcessor, DistinctEventPayloadSizeContract) {
    constexpr std::size_t kQueueSize = 128; // Must be power of 2 and >= 64
    static_assert(Event256::PayloadSize == 256);

    std::atomic<std::uint64_t> processed256{0};
    Processor256x2 processor(kQueueSize, [&processed256](std::unique_ptr<Event256> event) {
        if (event != nullptr) {
            event->markProcessed();
            processed256.fetch_add(event->processCount(), std::memory_order_relaxed);
        }
    });

    const QueueEnqueueResult res = processor.enqueue(Event256::make(42ULL));
    EXPECT_TRUE(res.isOk());

    processor.drainAndJoin();
    EXPECT_EQ(processed256.load(std::memory_order_acquire), 1ULL);
}

} // namespace

} // namespace Systic::System::Concurrency::Asynchronous::Queue::Test