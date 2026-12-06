#include <cstddef>
#include <cstdint>

#include "../Producer/QueueEvent.hpp"

import Systic.System.Concurrency.Asynchronous.Queue.DrainingQueueProcessor;

namespace {

using Systic::System::Concurrency::Asynchronous::Queue::QueueEnqueueResult;
using Systic::System::Concurrency::Asynchronous::Queue::QueueEnqueueStatus;
using Systic::System::Concurrency::Asynchronous::Queue::WorkerAcquisitionResult;
using Systic::System::Concurrency::Asynchronous::Queue::WorkerAcquisitionStatus;
using Systic::System::Concurrency::Asynchronous::Queue::Test::QueueEvent;

// QueueEvent layout and payload size contracts across representative sizes
static_assert(QueueEvent<0>::PayloadSize == 0);
static_assert(QueueEvent<64>::PayloadSize == 64);
static_assert(QueueEvent<1024>::PayloadSize == 1024);

// WorkerAcquisitionResult constexpr contracts
constexpr WorkerAcquisitionResult defaultWorkerAcquisition{};
static_assert(defaultWorkerAcquisition.status == WorkerAcquisitionStatus::NotInvoked);
static_assert(!defaultWorkerAcquisition.acquired());
static_assert(!static_cast<bool>(defaultWorkerAcquisition));
static_assert(defaultWorkerAcquisition == WorkerAcquisitionStatus::NotInvoked);
static_assert(!(defaultWorkerAcquisition == WorkerAcquisitionStatus::NewWorkerAcquired));

constexpr WorkerAcquisitionResult newWorkerAcquisition{WorkerAcquisitionStatus::NewWorkerAcquired};
static_assert(newWorkerAcquisition.status == WorkerAcquisitionStatus::NewWorkerAcquired);
static_assert(newWorkerAcquisition.acquired());
static_assert(static_cast<bool>(newWorkerAcquisition));
static_assert(newWorkerAcquisition == WorkerAcquisitionStatus::NewWorkerAcquired);

constexpr WorkerAcquisitionResult reacquiredWorkerAcquisition{WorkerAcquisitionStatus::WorkerReAcquired};
static_assert(reacquiredWorkerAcquisition.status == WorkerAcquisitionStatus::WorkerReAcquired);
static_assert(reacquiredWorkerAcquisition.acquired());
static_assert(static_cast<bool>(reacquiredWorkerAcquisition));
static_assert(reacquiredWorkerAcquisition == WorkerAcquisitionStatus::WorkerReAcquired);
static_assert(newWorkerAcquisition != reacquiredWorkerAcquisition);

constexpr WorkerAcquisitionResult invalidCallbackAcquisition{WorkerAcquisitionStatus::InvalidCallback};
static_assert(invalidCallbackAcquisition.status == WorkerAcquisitionStatus::InvalidCallback);
static_assert(!invalidCallbackAcquisition.acquired());
static_assert(!static_cast<bool>(invalidCallbackAcquisition));
static_assert(invalidCallbackAcquisition == WorkerAcquisitionStatus::InvalidCallback);

// QueueEnqueueResult constexpr contracts
constexpr QueueEnqueueResult defaultEnqueueResult{};
static_assert(defaultEnqueueResult.status == QueueEnqueueStatus::QueueFull);
static_assert(defaultEnqueueResult.workerAcquisitionResult.status == WorkerAcquisitionStatus::NotInvoked);
static_assert(!defaultEnqueueResult.isOk());
static_assert(!static_cast<bool>(defaultEnqueueResult));
static_assert(!(defaultEnqueueResult == QueueEnqueueStatus::QueueFull));

constexpr QueueEnqueueResult validNewWorkerEnqueue{QueueEnqueueStatus::Enqueued, newWorkerAcquisition};
static_assert(validNewWorkerEnqueue.status == QueueEnqueueStatus::Enqueued);
static_assert(validNewWorkerEnqueue.workerAcquisitionResult == newWorkerAcquisition);
static_assert(validNewWorkerEnqueue.isOk());
static_assert(static_cast<bool>(validNewWorkerEnqueue));
static_assert(validNewWorkerEnqueue == QueueEnqueueStatus::Enqueued);
static_assert(validNewWorkerEnqueue == QueueEnqueueResult{QueueEnqueueStatus::Enqueued, newWorkerAcquisition});

constexpr QueueEnqueueResult validReacquiredWorkerEnqueue{QueueEnqueueStatus::Enqueued, reacquiredWorkerAcquisition};
static_assert(validReacquiredWorkerEnqueue.isOk());
static_assert(static_cast<bool>(validReacquiredWorkerEnqueue));
static_assert(validReacquiredWorkerEnqueue == QueueEnqueueStatus::Enqueued);

// Item enqueued without acquiring a worker must not count as ok or == Enqueued
constexpr QueueEnqueueResult unacquiredEnqueue{
    QueueEnqueueStatus::Enqueued,
    WorkerAcquisitionResult{WorkerAcquisitionStatus::NotInvoked}};
static_assert(!unacquiredEnqueue.isOk());
static_assert(!static_cast<bool>(unacquiredEnqueue));
static_assert(!(unacquiredEnqueue == QueueEnqueueStatus::Enqueued));

// Error statuses must never count as ok even with a worker result attached
constexpr QueueEnqueueResult queueFullResult{QueueEnqueueStatus::QueueFull, newWorkerAcquisition};
constexpr QueueEnqueueResult invalidItemResult{QueueEnqueueStatus::InvalidItem, newWorkerAcquisition};
constexpr QueueEnqueueResult workerPoolIssueResult{QueueEnqueueStatus::WorkerPoolIssue, newWorkerAcquisition};

static_assert(!queueFullResult.isOk());
static_assert(!static_cast<bool>(queueFullResult));
static_assert(!invalidItemResult.isOk());
static_assert(!static_cast<bool>(invalidItemResult));
static_assert(!workerPoolIssueResult.isOk());
static_assert(!static_cast<bool>(workerPoolIssueResult));

} // namespace