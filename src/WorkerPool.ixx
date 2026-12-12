module;

#include <atomic>
#include <bit>
#include <cstdint>
#include <functional>
#include <optional>
#include <thread>
#include <utility>
#include <vector>

export module Systic.System.Concurrency.Asynchronous.Queue.DrainingQueueProcessor:WorkerPool;

import :WorkerAcquisitionResult;

export namespace Systic::System::Concurrency::Asynchronous::Queue {

/**
 * @Goal Manage worker threads, atomic completion bitmasks, and worker lifecycle for queue execution.
 * @RecommendedUsage Use as a bounded worker pool with power-of-two capacity and drain-and-exit workers.
 * @UnrecommendedUsage Do not use when concurrent external threads mutate worker entries without external synchronization.
 * @Kind Type
 * @Complexity O(T_MaxWorkers) for worker scan/teardown; O(1) for bitmask updates.
 */
template <std::uint64_t T_MaxWorkers = 64>
    requires (T_MaxWorkers > 0 && std::has_single_bit(T_MaxWorkers))
class WorkerPool {
    public:
        /**
         * @Goal Construct a WorkerPool with pre-sized worker slots and zeroed completion bitmasks.
         * @Kind Constructor
         * @Complexity O(T_MaxWorkers).
         */
        WorkerPool() {
            this->workers.resize(static_cast<std::size_t>(T_MaxWorkers));
            for (auto& word : this->completionBitmask) {
                word.store(0ULL, std::memory_order_relaxed);
            }
        }

        /**
         * @Goal Stop and join all worker threads on destruction.
         * @Kind Destructor
         * @Complexity O(T_MaxWorkers).
         */
        ~WorkerPool() {
            this->drainAndJoin();
        }

        /**
         * @Goal Disable copy and move semantics for WorkerPool to prevent accidental resource sharing.
         * @Kind DeletedOperations
         * @Complexity O(1).
         */
        WorkerPool(const WorkerPool&) = delete;

        /**
         * @Goal Disable copy and move semantics for WorkerPool to prevent accidental resource sharing.
         * @Kind DeletedOperations
         * @Complexity O(1).
         */
        WorkerPool& operator=(const WorkerPool&) = delete;

        /**
         * @Goal Disable move semantics for WorkerPool to prevent accidental resource sharing.
         * @Kind DeletedOperations
         * @Complexity O(1).
         */
        WorkerPool(WorkerPool&&) noexcept = delete;

        /**
         * @Goal Disable move semantics for WorkerPool to prevent accidental resource sharing.
         * @Kind DeletedOperations
         * @Complexity O(1).
         */
        WorkerPool& operator=(WorkerPool&&) noexcept = delete;

        /**
         * @Goal Spawn or reuse a worker in the first free entry to execute callback and mark completion.
         * @Kind Mutator
         * @Complexity O(T_MaxWorkers).
         * @param callback The function to execute in the worker thread.
         * @return A WorkerAcquisitionResult indicating whether a new worker was acquired or if waiting is required.
         */
        [[nodiscard]] WorkerAcquisitionResult run(std::function<void()> callback) {
            if (!callback) {
                return WorkerAcquisitionResult{WorkerAcquisitionStatus::InvalidCallback};
            }

            this->joinCompletedWorkers();

            for (std::size_t workerIndex = 0; workerIndex < this->workers.size(); ++workerIndex) {
                const std::size_t wordIndex = workerIndex >> 6ULL;
                std::uint64_t completionWordSnapshot =
                    this->completionBitmask[wordIndex].load(std::memory_order_acquire);
                const std::uint64_t mask = 1ULL << (workerIndex & 63ULL);

                if (!(completionWordSnapshot & mask) &&
                    this->completionBitmask[wordIndex].compare_exchange_weak(
                        completionWordSnapshot,
                        completionWordSnapshot | mask,
                        std::memory_order_release)) {
                    auto& slot = this->workers[workerIndex];
                    if (slot.has_value()) {
                        if (slot->joinable()) {
                            slot->join();
                        }
                    }
                    slot.emplace([this, workerIndex, callback]() mutable {
                        callback();
                        this->markWorkerCompleted(workerIndex);
                    });

                    return WorkerAcquisitionResult{WorkerAcquisitionStatus::NewWorkerAcquired};
                }
            }

            return WorkerAcquisitionResult{WorkerAcquisitionStatus::WaitingForWorkerToFinish};
        }

        /**
         * @Goal Query whether the worker pool currently has active workers.
         * @Kind Query
         * @Complexity O(WordCount).
         * @return True if there are active workers; otherwise, false.
         */
        [[nodiscard]] bool isRunning() const noexcept {
            return this->getNumberOfActiveWorker() > 0;
        }

        /**
         * @Goal Return an approximate snapshot of active workers across all bitmask words at time t.
         * @Kind Query
         * @Complexity O(WordCount).
         * @return The number of active workers in the pool.
         */
        [[nodiscard]] std::size_t getNumberOfActiveWorker() const noexcept {
            std::size_t numberOfActiveWorkers = 0;

            for (std::size_t wordIndex = 0; wordIndex < WorkerPool::WordCount; ++wordIndex) {
                const std::uint64_t bitmaskWord =
                    this->completionBitmask[wordIndex].load(std::memory_order_acquire);
                numberOfActiveWorkers += static_cast<std::size_t>(std::popcount(bitmaskWord));
            }

            return numberOfActiveWorkers;
        }

        /**
         * @Goal Stop all workers and join them to ensure clean shutdown.
         * @Kind Lifecycle
         * @Complexity O(T_MaxWorkers).
         */
        void drainAndJoin() {
            for (auto& worker : this->workers) {
                if (worker.has_value()) {
                    if (worker->joinable()) {
                        worker->join();
                    }
                    worker.reset();
                }
            }
            for (std::size_t wordIndex = 0; wordIndex < WorkerPool::WordCount; ++wordIndex)
            {
                this->completionBitmask[wordIndex].store(0ULL, std::memory_order_release);
            }
        }

    private:
        /**
         * @Goal Calculate the number of 64-bit words needed to represent T_MaxWorkers.
         */
        static constexpr std::size_t WordCount =
            (static_cast<std::size_t>(T_MaxWorkers) + 63ULL) >> 6;

        /**
         * @Goal Store worker threads in a vector of optional jthreads, allowing for dynamic spawning and joining.
         */
        std::vector<std::optional<std::jthread>> workers;

        /**
         * @Goal Store completion status for each worker in a vector of 64-bit atomic bitmasks.
         */
        std::atomic<std::uint64_t> completionBitmask[WorkerPool::WordCount]{};

        /**
         * @Goal Mark a worker as completed in its corresponding 64-bit atomic bitmask word.
         * @Kind HotPath
         * @Complexity O(1).
         */
        void markWorkerCompleted(std::size_t workerIndex) noexcept {
            const std::size_t wordIndex = workerIndex >> 6;
            const std::size_t bitIndex = workerIndex & 63ULL;
            this->completionBitmask[wordIndex].fetch_and(~(1ULL << bitIndex), std::memory_order_release);
        }

        /**
         * @Goal Join and release worker threads marked completed in the atomic bitmask words.
         * @RecommendedUsage Call from the single spawning thread before scanning for available worker slots.
         * @UnrecommendedUsage Do not call concurrently from multiple spawner threads without external synchronization.
         * @Kind ColdPath
         * @Complexity O(T_MaxWorkers).
         */
        void joinCompletedWorkers() {
            for (std::size_t wordIndex = 0; wordIndex < WorkerPool::WordCount; ++wordIndex) {
                for (std::size_t bitIndex = 0; bitIndex < 64; ++bitIndex) {
                    const std::uint64_t mask = 1ULL << bitIndex;
                    const std::uint64_t bits =
                        this->completionBitmask[wordIndex].load(std::memory_order_acquire);
                    if ((bits & mask) == 0ULL) {
                        const std::size_t workerIndex = (wordIndex << 6) | bitIndex;
                        if (workerIndex < this->workers.size() && this->workers[workerIndex].has_value()) {
                            if (this->workers[workerIndex]->joinable()) {
                                this->workers[workerIndex]->join();
                            }
                            this->workers[workerIndex].reset();
                        }
                    }
                }
            }
        }
    };

} // namespace Systic::System::Concurrency::Asynchronous::Queue