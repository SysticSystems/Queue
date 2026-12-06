#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace Systic::System::Concurrency::Asynchronous::Queue::Test {

    template <std::size_t T_Size = 0>
    class QueueEvent {
    public:
        static constexpr std::size_t PayloadSize = T_Size;

        explicit QueueEvent(std::uint64_t eventId = 0) noexcept
            : id_(eventId) {
            ++this->constructionIncrement_;
        }

        ~QueueEvent() noexcept {
            ++this->destructionIncrement_;
        }

        QueueEvent(const QueueEvent&) = delete;
        QueueEvent& operator=(const QueueEvent&) = delete;
        QueueEvent(QueueEvent&&) = delete;
        QueueEvent& operator=(QueueEvent&&) = delete;

        void markProcessed() noexcept {
            ++this->processIncrement_;
        }

        [[nodiscard]] std::uint64_t id() const noexcept {
            return this->id_;
        }

        [[nodiscard]] std::uint64_t constructionCount() const noexcept {
            return this->constructionIncrement_;
        }

        [[nodiscard]] std::uint64_t destructionCount() const noexcept {
            return this->destructionIncrement_;
        }

        [[nodiscard]] std::uint64_t processCount() const noexcept {
            return this->processIncrement_;
        }

        [[nodiscard]] static std::unique_ptr<QueueEvent<T_Size>> make(std::uint64_t eventId = 0) {
            return std::make_unique<QueueEvent<T_Size>>(eventId);
        }

    private:
        std::uint64_t id_{0};
        std::uint64_t constructionIncrement_{0};
        std::uint64_t destructionIncrement_{0};
        std::uint64_t processIncrement_{0};
        [[no_unique_address]] std::array<std::byte, T_Size> payload_{};
    };

} // namespace Systic::System::Concurrency::Asynchronous::Queue::Test