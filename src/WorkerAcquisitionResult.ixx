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
        WorkerAcquisitionStatus status{WorkerAcquisitionStatus::NotInvoked};

        constexpr explicit WorkerAcquisitionResult(
            WorkerAcquisitionStatus initialStatus = WorkerAcquisitionStatus::NotInvoked) noexcept
            : status(initialStatus) {}

        [[nodiscard]] constexpr bool acquired() const noexcept {
            return this->status == WorkerAcquisitionStatus::NewWorkerAcquired ||
                   this->status == WorkerAcquisitionStatus::WorkerReAcquired ||
                       this->status == WorkerAcquisitionStatus::WaitingForWorkerToFinish;
        }

        [[nodiscard]] constexpr explicit operator bool() const noexcept {
            return this->acquired();
        }

        [[nodiscard]] friend constexpr bool operator==(
            const WorkerAcquisitionResult& lhs,
            const WorkerAcquisitionResult& rhs) noexcept = default;

        [[nodiscard]] friend constexpr bool operator==(
            const WorkerAcquisitionResult& lhs,
            WorkerAcquisitionStatus rhs) noexcept {
            return lhs.status == rhs;
        }
    };

} // namespace Systic::System::Concurrency::Asynchronous::Queue