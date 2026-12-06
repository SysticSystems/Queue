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
        QueueEnqueueStatus status{QueueEnqueueStatus::QueueFull};
        WorkerAcquisitionResult workerAcquisitionResult{};

        constexpr QueueEnqueueResult() noexcept = default;

        constexpr QueueEnqueueResult(
            QueueEnqueueStatus enqueueStatus,
            WorkerAcquisitionResult acquisitionResult = WorkerAcquisitionResult{WorkerAcquisitionStatus::NotInvoked}) noexcept
            : status(enqueueStatus), workerAcquisitionResult(acquisitionResult) {}

        [[nodiscard]] constexpr bool isOk() const noexcept {
            return this->status == QueueEnqueueStatus::Enqueued &&
                   this->workerAcquisitionResult.acquired();
        }

        [[nodiscard]] constexpr explicit operator bool() const noexcept {
            return this->isOk();
        }

        [[nodiscard]] friend constexpr bool operator==(
            const QueueEnqueueResult& lhs,
            const QueueEnqueueResult& rhs) noexcept = default;

        [[nodiscard]] friend constexpr bool operator==(
            const QueueEnqueueResult& lhs,
            QueueEnqueueStatus rhs) noexcept {
            return lhs.status == rhs && lhs.workerAcquisitionResult.acquired();
        }
    };

} // namespace Systic::System::Concurrency::Asynchronous::Queue