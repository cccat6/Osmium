export module Osmium.Core.RelaySendWindow;

import std;

export namespace Osmium::Core
{
    class RelaySendWindow final
    {
    public:
        explicit RelaySendWindow(int maxBytes = 1024 * 1024) noexcept;
        void Reset() noexcept;
        void Reset(int maxBytes) noexcept;
        std::int64_t InFlight() const noexcept;
        int Available() const noexcept;
        int QueueBudgetMs() const noexcept;
        void Sent(int bytes, std::int64_t nowMs);
        bool Acknowledge(std::int64_t received, std::int64_t nowMs) noexcept;

    private:
        static constexpr int MinBytes = 48 * 1024;
        static constexpr std::int64_t SampleIntervalMs = 200;
        std::mutex mutex_;
        std::deque<std::pair<std::int64_t, std::int64_t>> pending_;
        int maxBytes_;
        std::atomic<std::int64_t> sent_{};
        std::atomic<std::int64_t> received_{};
        std::int64_t sampleBytes_{};
        std::int64_t sampleMs_{};
        std::int64_t minAckMs_{ std::numeric_limits<std::int64_t>::max() };
        std::int64_t sampleMinAckMs_{ std::numeric_limits<std::int64_t>::max() };
        std::int64_t samplePeakBytes_{}, holdGrowthUntil_{}, lastAckMs_{};
        std::atomic<int> limit_{ 256 * 1024 };
        std::atomic<int> queueBudgetMs_{ 160 };
    };
}
