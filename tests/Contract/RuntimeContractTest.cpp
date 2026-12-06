#include <cstddef>
#include <cstdint>
#include <memory>
#include <tuple>

#include <gtest/gtest.h>

#include "../Producer/QueueEvent.hpp"

import Systic.System.Concurrency.Asynchronous.Queue.DrainingQueueProcessor;

namespace Systic::System::Concurrency::Asynchronous::Queue::Test {

namespace {

using Queue::QueueEnqueueResult;
using Queue::QueueEnqueueStatus;
using Queue::WorkerAcquisitionResult;
using Queue::WorkerAcquisitionStatus;

/**
 * @brief Verifies default state, acquired() / bool() conversions, and
 *        equality semantics across all WorkerAcquisitionStatus values.
 */
TEST(Contract_WorkerAcquisitionResult, DefaultAndStatusSemantics) {
    // Default result represents a non-invoked worker acquisition.
    constexpr WorkerAcquisitionResult defaultRes{};
    EXPECT_EQ(defaultRes.status, WorkerAcquisitionStatus::NotInvoked);
    EXPECT_FALSE(defaultRes.acquired());
    EXPECT_FALSE(static_cast<bool>(defaultRes));
    EXPECT_TRUE(defaultRes == WorkerAcquisitionStatus::NotInvoked);
    EXPECT_FALSE(defaultRes == WorkerAcquisitionStatus::NewWorkerAcquired);

    constexpr WorkerAcquisitionResult newWorker{WorkerAcquisitionStatus::NewWorkerAcquired};
    constexpr WorkerAcquisitionResult reacquiredWorker{WorkerAcquisitionStatus::WorkerReAcquired};
    constexpr WorkerAcquisitionResult invalidCallback{WorkerAcquisitionStatus::InvalidCallback};

    // Active worker acquisition statuses evaluate as acquired and truthy.
    EXPECT_TRUE(newWorker.acquired());
    EXPECT_TRUE(static_cast<bool>(newWorker));
    EXPECT_TRUE(newWorker == WorkerAcquisitionStatus::NewWorkerAcquired);

    EXPECT_TRUE(reacquiredWorker.acquired());
    EXPECT_TRUE(static_cast<bool>(reacquiredWorker));
    EXPECT_TRUE(reacquiredWorker == WorkerAcquisitionStatus::WorkerReAcquired);
    EXPECT_NE(newWorker, reacquiredWorker);

    // Invalid callback does not acquire a worker slot.
    EXPECT_FALSE(invalidCallback.acquired());
    EXPECT_FALSE(static_cast<bool>(invalidCallback));
    EXPECT_TRUE(invalidCallback == WorkerAcquisitionStatus::InvalidCallback);
}

/**
 * @brief Verifies QueueEnqueueResult requires both Enqueued status and an
 *        acquired worker to be considered successful (isOk(), bool(), == Enqueued).
 */
TEST(Contract_QueueEnqueueResult, OkAndEqualitySemantics) {
    constexpr WorkerAcquisitionResult newWorker{WorkerAcquisitionStatus::NewWorkerAcquired};
    constexpr WorkerAcquisitionResult reacquiredWorker{WorkerAcquisitionStatus::WorkerReAcquired};
    constexpr WorkerAcquisitionResult notInvoked{WorkerAcquisitionStatus::NotInvoked};

    // Default result starts in QueueFull without a worker acquisition.
    constexpr QueueEnqueueResult defaultRes{};
    EXPECT_EQ(defaultRes.status, QueueEnqueueStatus::QueueFull);
    EXPECT_EQ(defaultRes.workerAcquisitionResult.status, WorkerAcquisitionStatus::NotInvoked);
    EXPECT_FALSE(defaultRes.isOk());
    EXPECT_FALSE(static_cast<bool>(defaultRes));
    EXPECT_FALSE(defaultRes == QueueEnqueueStatus::QueueFull);

    // Enqueued with a newly spawned or reacquired worker succeeds.
    constexpr QueueEnqueueResult okNew{QueueEnqueueStatus::Enqueued, newWorker};
    EXPECT_EQ(okNew.status, QueueEnqueueStatus::Enqueued);
    EXPECT_EQ(okNew.workerAcquisitionResult, newWorker);
    EXPECT_TRUE(okNew.isOk());
    EXPECT_TRUE(static_cast<bool>(okNew));
    EXPECT_TRUE(okNew == QueueEnqueueStatus::Enqueued);
    EXPECT_TRUE(okNew == (QueueEnqueueResult{QueueEnqueueStatus::Enqueued, newWorker}));

    constexpr QueueEnqueueResult okReacquired{QueueEnqueueStatus::Enqueued, reacquiredWorker};
    EXPECT_TRUE(okReacquired.isOk());
    EXPECT_TRUE(static_cast<bool>(okReacquired));
    EXPECT_TRUE(okReacquired == QueueEnqueueStatus::Enqueued);

    // Enqueued item without an acquired worker must not count as ok or == Enqueued.
    constexpr QueueEnqueueResult unacquiredEnqueue{QueueEnqueueStatus::Enqueued, notInvoked};
    EXPECT_FALSE(unacquiredEnqueue.isOk());
    EXPECT_FALSE(static_cast<bool>(unacquiredEnqueue));
    EXPECT_FALSE(unacquiredEnqueue == QueueEnqueueStatus::Enqueued);

    // Failure enqueue statuses must never count as ok even with an acquired worker result.
    constexpr QueueEnqueueResult queueFull{QueueEnqueueStatus::QueueFull, newWorker};
    constexpr QueueEnqueueResult invalidItem{QueueEnqueueStatus::InvalidItem, newWorker};
    constexpr QueueEnqueueResult poolIssue{QueueEnqueueStatus::WorkerPoolIssue, newWorker};

    EXPECT_FALSE(queueFull.isOk());
    EXPECT_FALSE(static_cast<bool>(queueFull));
    EXPECT_FALSE(invalidItem.isOk());
    EXPECT_FALSE(static_cast<bool>(invalidItem));
    EXPECT_FALSE(poolIssue.isOk());
    EXPECT_FALSE(static_cast<bool>(poolIssue));
}

/**
 * @brief Compile-time size tag wrapper used to instantiate typed QueueEvent tests.
 * @tparam T_Size Payload byte size passed to QueueEvent<T_Size>.
 */
template <std::size_t T_Size>
struct EventSizeTag {
    static constexpr std::size_t size = T_Size;
};

/**
 * @brief Typed fixture base for QueueEvent<T_Tag::size> contract checks.
 * @tparam T_Tag Specialization of EventSizeTag specifying payload size.
 */
template <typename T_Tag>
class Contract_QueueEventTyped : public ::testing::Test {};

// Representative payload sizes covering zero-size, small, medium, and page-sized events.
using EventSizes = ::testing::Types<
    EventSizeTag<0>,
    EventSizeTag<64>,
    EventSizeTag<512>,
    EventSizeTag<4096>>;

TYPED_TEST_SUITE(Contract_QueueEventTyped, EventSizes);

/**
 * @brief Checks PayloadSize, event ID preservation, and construction/process/destruction
 *        counter transitions across all configured payload sizes.
 */
TYPED_TEST(Contract_QueueEventTyped, TracksLifecycleCountersAndPayloadSize) {
    constexpr std::size_t expectedSize = TypeParam::size;
    static_assert(QueueEvent<expectedSize>::PayloadSize == expectedSize);

    std::uint64_t destructionsBeforeExit = 0;
    {
        // Factory allocates a unique_ptr with initial constructionCount == 1.
        std::unique_ptr<QueueEvent<expectedSize>> event = QueueEvent<expectedSize>::make(77ULL);
        ASSERT_NE(event, nullptr);
        EXPECT_EQ(event->id(), 77ULL);
        EXPECT_EQ(event->constructionCount(), 1ULL);
        EXPECT_EQ(event->processCount(), 0ULL);
        EXPECT_EQ(event->destructionCount(), 0ULL);

        event->markProcessed();
        event->markProcessed();
        EXPECT_EQ(event->processCount(), 2ULL);

        // Snapshot before scope exit because event is destroyed when leaving the block.
        destructionsBeforeExit = event->destructionCount();
    }

    EXPECT_EQ(destructionsBeforeExit, 0ULL);
}

} // namespace

} // namespace Systic::System::Concurrency::Asynchronous::Queue::Test