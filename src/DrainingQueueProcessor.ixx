module;

#include <bit>
#include <cstdint>
#include <functional>
#include <memory>
#include <utility>

export module Systic.System.Concurrency.Asynchronous.Queue.DrainingQueueProcessor;

export import :QueueEnqueueResult;
export import :WorkerAcquisitionResult;
export import :WorkerPool;
import Systic.System.Concurrency.SlotThreadSafe;

export namespace Systic::System::Concurrency::Asynchronous::Queue {

/**
 * @Goal Enqueue unique_ptr items into SlotThreadSafe and drain them via WorkerPool while forwarding pool running state.
 * @RecommendedUsage Use with a bounded power-of-two worker count and drain-and-exit workers consuming unique_ptr slots.
 * @UnrecommendedUsage Do not use if external callers mutate queue slots outside SlotThreadSafe's slot protocol.
 * @Kind Type
 * @Complexity O(1) enqueue and worker dispatch; O(N) draining queued items.
 */
template <typename T, std::uint64_t T_MaxWorkers = 64>
    requires (T_MaxWorkers > 0 && std::has_single_bit(T_MaxWorkers))
class DrainingQueueProcessor {
    public:
    /**
     * Callback signature for processing dequeued unique_ptr items.
     */
    using ItemCallback = std::function<void(std::unique_ptr<T>)>;

        /**
         * @Goal Construct a DrainingQueueProcessor with a user item callback and initialize the WorkerPool.
         * @Kind Constructor
         * @Complexity O(T_MaxWorkers).
         * @param size The maximum number of items that can be enqueued in the internal queue.
         * @param callback The user-defined callback to process dequeued items.
         */
        explicit DrainingQueueProcessor(std::size_t size, ItemCallback callback)
            : userCallback(std::move(callback)), queue(size), pool() {}

        /**
         * @Goal Stop the underlying WorkerPool and join active workers on destruction.
         * @Kind Destructor
         * @Complexity O(T_MaxWorkers).
         */
        ~DrainingQueueProcessor() {
            this->drainAndJoin();
        }

        DrainingQueueProcessor(const DrainingQueueProcessor&) = delete;
        DrainingQueueProcessor& operator=(const DrainingQueueProcessor&) = delete;
        DrainingQueueProcessor(DrainingQueueProcessor&&) noexcept = delete;
        DrainingQueueProcessor& operator=(DrainingQueueProcessor&&) noexcept = delete;

        /**
         * @Goal Add a unique_ptr item to SlotThreadSafe and dispatch a drain worker on WorkerPool.
         * @Kind Mutator
         * @Complexity O(1) enqueue; O(T_MaxWorkers) worker dispatch.
         * @param item The unique_ptr item to enqueue for processing.
         * @return A QueueEnqueueResult indicating the enqueue status and worker acquisition result.
         */
        [[nodiscard]] QueueEnqueueResult enqueue(std::unique_ptr<T> item) {
            if (!item) {
                return QueueEnqueueResult{QueueEnqueueStatus::InvalidItem};
            }

            if (!this->userCallback) {
                return QueueEnqueueResult{QueueEnqueueStatus::WorkerPoolIssue};
            }

            SlotOperationResult<std::size_t> enqueueResult = {};

            if (!(enqueueResult = this->queue.add(std::move(item))).isSuccess()) {
                return QueueEnqueueResult{QueueEnqueueStatus::QueueFull};
            }

            const std::size_t startIndex = enqueueResult.getValue();
            std::function<void()> callback = [this, startIndex]() {
                std::size_t cursor = startIndex;
                Systic::System::Concurrency::SlotOperationResult<std::unique_ptr<T>> acquiredSlotOperationResult = {};

                while ((acquiredSlotOperationResult = this->queue.acquireFirstReadySlot(cursor)).isSuccess()) {
                    this->userCallback(std::move(acquiredSlotOperationResult.getValue()));
                    cursor += 64ULL;
                }
            };

            const WorkerAcquisitionResult workerAcquisitionResult = this->pool.run(std::move(callback));

            if (workerAcquisitionResult) {
                return QueueEnqueueResult{QueueEnqueueStatus::Enqueued, workerAcquisitionResult};
            }

            return QueueEnqueueResult{QueueEnqueueStatus::WorkerPoolIssue, workerAcquisitionResult};
        }

        /**
         * @Goal Forward the current running state from the underlying WorkerPool.
         * @Kind Query
         * @Complexity O(1).
         * @return True if the WorkerPool is running; otherwise, false.
         */
        [[nodiscard]] bool isRunning() const noexcept {
            return this->pool.isRunning();
        }

        /**
         * @Goal Get the number of active workers in the underlying WorkerPool.
         * @Kind Hot
         * @Complexity O(1).
         * @return The number of active workers in the underlying WorkerPool.
         */
        [[nodiscard]] std::size_t getNumberOfActiveWorker() const noexcept {
            return this->pool.getNumberOfActiveWorker();
        }

        /**
         * @Goal Force the underlying WorkerPool to stop and join all workers.
         * @Kind Lifecycle
         * @Complexity O(T_MaxWorkers).
         */
        void drainAndJoin() {
            this->pool.drainAndJoin();
        }

    private:
        /**
         * @Goal Holds the internal SlotThreadSafe queue for unique_ptr items.
         */
        Systic::System::Concurrency::SlotThreadSafe<T> queue;

        /**
         * @Goal Holds the underlying WorkerPool for draining queued items.
         */
        ItemCallback userCallback;

        /**
         * @Goal Holds the underlying WorkerPool for draining queued items.
         */
        WorkerPool<T_MaxWorkers> pool;
    };

} // namespace Systic::System::Concurrency::Asynchronous::Queue