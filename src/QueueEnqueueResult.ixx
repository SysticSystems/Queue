module;

#include <cstdint>

export module Systic.System.Concurrency.Asynchronous.Queue.DrainingQueueProcessor:QueueEnqueueResult;

import :WorkerAcquisitionResult;

export namespace Systic::System::Concurrency::Asynchronous::Queue {

    /// Outcome of validating and adding the user item to the queue.
    enum class QueueEnqueueStatus : std::uint8_t {
        Enqueued,        // Item was valid and added to the queue.
        QueueFull,       // Queue had no free slot for the item.
        InvalidItem,     // Provided item pointer was null.
        WorkerPoolIssue, // WorkerPool failed to acquire a worker slot for the drain callback.
    };

    /// Holds the item enqueue status separately from the worker pool acquisition result.
    struct [[nodiscard]] QueueEnqueueResult {
        /**
         * @Goal Represents the outcome of attempting to enqueue an item into the DrainingQueueProcessor.
         */
        QueueEnqueueStatus status{QueueEnqueueStatus::QueueFull};

        /**
         * @Goal Represents the outcome of attempting to acquire a worker from the underlying WorkerPool for processing the item.
         */
        WorkerAcquisitionResult workerAcquisitionResult{};

        /**
         * @Goal Constructs a QueueEnqueueResult with default status of QueueFull and uninitialized WorkerAcquisitionResult.
         */
        constexpr QueueEnqueueResult() noexcept = default;

        /**
         * @Goal Constructs a QueueEnqueueResult with the specified enqueue status and worker acquisition result.
         * @param enqueueStatus The status of the enqueue operation.
         * @param acquisitionResult The result of the worker acquisition attempt.
         */
        constexpr QueueEnqueueResult(
            QueueEnqueueStatus enqueueStatus,
            WorkerAcquisitionResult acquisitionResult = WorkerAcquisitionResult{WorkerAcquisitionStatus::NotInvoked}) noexcept
            : status(enqueueStatus), workerAcquisitionResult(acquisitionResult) {}

        /**
         * @Goal Determines if the enqueue operation was successful.
         * @return True if the item was enqueued and a worker was acquired; otherwise, false.
         */
        [[nodiscard]] constexpr bool isOk() const noexcept {
            return this->status == QueueEnqueueStatus::Enqueued &&
                   this->workerAcquisitionResult.acquired();
        }

        /**
         * @Goal Determines if the enqueue operation failed.
         * @return True if the item was not enqueued or a worker was not acquired; otherwise, false.
         */
        [[nodiscard]] constexpr explicit operator bool() const noexcept {
            return this->isOk();
        }

        /**
         * @Goal Compares two QueueEnqueueResult instances for equality.
         * @param lhs The first instance to compare.
         * @param rhs The second instance to compare.
         * @return True if both instances are equal; otherwise, false.
         */
        [[nodiscard]] friend constexpr bool operator==(
            const QueueEnqueueResult& lhs,
            const QueueEnqueueResult& rhs) noexcept = default;

        /**
         * @Goal Compares a QueueEnqueueResult instance with a QueueEnqueueStatus for equality.
         * @param lhs The QueueEnqueueResult instance to compare.
         * @param rhs The QueueEnqueueStatus to compare against.
         * @return True if the status of the result matches the specified status and a worker was acquired; otherwise, false.
         */
        [[nodiscard]] friend constexpr bool operator==(
            const QueueEnqueueResult& lhs,
            QueueEnqueueStatus rhs) noexcept {
            return lhs.status == rhs && lhs.workerAcquisitionResult.acquired();
        }
    };

} // namespace Systic::System::Concurrency::Asynchronous::Queue