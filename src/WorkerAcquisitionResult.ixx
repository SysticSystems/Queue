module;

#include <cstdint>

export module Systic.System.Concurrency.Asynchronous.Queue.DrainingQueueProcessor:WorkerAcquisitionResult;

export namespace Systic::System::Concurrency::Asynchronous::Queue {

    /// Outcome of attempting to acquire a worker slot in WorkerPool.
    enum class WorkerAcquisitionStatus : std::uint8_t {
        NotInvoked,        // WorkerPool::run() was not called at all.
        NewWorkerAcquired, // Claimed an unused slot and spawned a new worker thread.
        WorkerReAcquired,  // Reclaimed a finished slot and reused its thread entry.
        WaitingForWorkerToFinish, // All slots are busy and caller must wait for a worker to finish.
        InvalidCallback,   // The provided callback was empty.
    };

    /// Wraps a WorkerAcquisitionStatus with an explicit boolean check for acquisition success.
    struct [[nodiscard]] WorkerAcquisitionResult {
        /**
         * @Goal Represents the outcome of attempting to acquire a worker from the underlying WorkerPool.
         */
        WorkerAcquisitionStatus status{WorkerAcquisitionStatus::NotInvoked};

        /**
         * @Goal Constructs a WorkerAcquisitionResult with the specified acquisition status.
         * @param initialStatus The status of the worker acquisition attempt.
         */
        constexpr explicit WorkerAcquisitionResult(
            WorkerAcquisitionStatus initialStatus = WorkerAcquisitionStatus::NotInvoked) noexcept
            : status(initialStatus) {}

        /**
         * @Goal Determines if a worker was successfully acquired.
         * @return True if a worker was acquired; otherwise, false.
         */
        [[nodiscard]] constexpr bool acquired() const noexcept {
            return this->status == WorkerAcquisitionStatus::NewWorkerAcquired ||
                   this->status == WorkerAcquisitionStatus::WorkerReAcquired ||
                       this->status == WorkerAcquisitionStatus::WaitingForWorkerToFinish;
        }

        /**
         * @Goal Provides an explicit boolean conversion to check if a worker was acquired.
         * @return True if a worker was acquired; otherwise, false.
         */
        [[nodiscard]] constexpr explicit operator bool() const noexcept {
            return this->acquired();
        }

        /**
         * @Goal Checks if two WorkerAcquisitionResult instances are equal.
         * @param lhs The first result to compare.
         * @param rhs The second result to compare.
         * @return True if the results are equal; otherwise, false.
         */
        [[nodiscard]] friend constexpr bool operator==(
            const WorkerAcquisitionResult& lhs,
            const WorkerAcquisitionResult& rhs) noexcept = default;

        /**
         * @Goal Checks if a WorkerAcquisitionResult and a WorkerAcquisitionStatus are equal.
         * @param lhs The result to compare.
         * @param rhs The status to compare.
         * @return True if the result and status are equal; otherwise, false.
         */
        [[nodiscard]] friend constexpr bool operator==(
            const WorkerAcquisitionResult& lhs,
            WorkerAcquisitionStatus rhs) noexcept {
            return lhs.status == rhs;
        }
    };

} // namespace Systic::System::Concurrency::Asynchronous::Queue