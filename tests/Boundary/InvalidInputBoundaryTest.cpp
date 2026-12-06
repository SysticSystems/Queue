/**
 * @file InvalidInputBoundaryTest.cpp
 * @brief Boundary tests for invalid enqueue inputs: null event pointers and
 *        empty/invalid processor callbacks.
 */

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>

#include <gtest/gtest.h>

#include "../Producer/QueueEvent.hpp"

import Systic.System.Concurrency.Asynchronous.Queue.DrainingQueueProcessor;

namespace Systic::System::Concurrency::Asynchronous::Queue::Test {

namespace {

using EventType = QueueEvent<64>;
using ProcessorType = DrainingQueueProcessor<EventType, 4>;
using Queue::QueueEnqueueResult;
using Queue::QueueEnqueueStatus;

constexpr std::size_t kValidQueueSize = 64;

/**
 * @brief Enqueuing a null unique_ptr fails with InvalidItem and never calls back.
 */
TEST(Boundary_InvalidInput, RejectsNullUniquePtr) {
    std::atomic<std::uint64_t> callbackCount{0};

    ProcessorType processor(kValidQueueSize, [&callbackCount](std::unique_ptr<EventType> item) {
        if (item != nullptr) {
            item->markProcessed();
        }
        callbackCount.fetch_add(1, std::memory_order_relaxed);
    });

    std::unique_ptr<EventType> nullEvent{};
    const QueueEnqueueResult result = processor.enqueue(std::move(nullEvent));

    EXPECT_FALSE(result.isOk());
    EXPECT_FALSE(static_cast<bool>(result));
    EXPECT_EQ(result.status, QueueEnqueueStatus::InvalidItem);

    processor.drainAndJoin();
    EXPECT_EQ(callbackCount.load(std::memory_order_acquire), 0ULL);
    EXPECT_FALSE(processor.isRunning());
}

/**
 * @brief Enqueuing a valid item against an empty callback reports WorkerPoolIssue.
 */
TEST(Boundary_InvalidInput, RejectsEmptyCallback) {
    ProcessorType processor(kValidQueueSize, ProcessorType::ItemCallback{});

    auto event = EventType::make(100ULL);
    ASSERT_NE(event, nullptr);
    EXPECT_EQ(event->processCount(), 0ULL);

    const QueueEnqueueResult result = processor.enqueue(std::move(event));

    EXPECT_FALSE(result.isOk());
    EXPECT_FALSE(static_cast<bool>(result));
    EXPECT_EQ(result.status, QueueEnqueueStatus::WorkerPoolIssue);

    processor.drainAndJoin();
    EXPECT_FALSE(processor.isRunning());
}

} // namespace

} // namespace Systic::System::Concurrency::Asynchronous::Queue::Test