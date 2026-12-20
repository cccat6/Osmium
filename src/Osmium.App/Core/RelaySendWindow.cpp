module Osmium.Core.RelaySendWindow;

import std;

namespace Osmium::Core
{
    RelaySendWindow::RelaySendWindow(int maxBytes) noexcept
        : maxBytes_(std::clamp(maxBytes, 256 * 1024, 4096 * 1024)) { }

    void RelaySendWindow::Reset() noexcept
    {
        Reset(maxBytes_);
    }

    void RelaySendWindow::Reset(int maxBytes) noexcept
    {
        maxBytes_ = std::clamp(maxBytes, 256 * 1024, 4096 * 1024);
        sent_ = 0;
        received_ = 0;
        sampleBytes_ = sampleMs_ = 0;
        pending_.clear();
        minAckMs_ = sampleMinAckMs_ = std::numeric_limits<std::int64_t>::max();
        samplePeakBytes_ = holdGrowthUntil_ = lastAckMs_ = 0;
        limit_ = 256 * 1024;
        queueBudgetMs_ = 160;
    }

    std::int64_t RelaySendWindow::InFlight() const noexcept
    {
        return std::max<std::int64_t>(0, sent_.load(std::memory_order_relaxed) - received_.load(std::memory_order_acquire));
    }

    int RelaySendWindow::Available() const noexcept
    {
        return static_cast<int>(std::max<std::int64_t>(0, limit_.load(std::memory_order_relaxed) - InFlight()));
    }

    int RelaySendWindow::QueueBudgetMs() const noexcept
    {
        return queueBudgetMs_.load(std::memory_order_relaxed);
    }

    void RelaySendWindow::Sent(int bytes, std::int64_t nowMs)
    {
        if (bytes <= 0) return;
        const std::scoped_lock lock(mutex_);
        const std::int64_t end = sent_.fetch_add(bytes, std::memory_order_release) + bytes;
        if (pending_.size() == 512) pending_.pop_front();
        pending_.emplace_back(end, nowMs);
        samplePeakBytes_ = std::max(samplePeakBytes_, end - received_.load());
    }

    bool RelaySendWindow::Acknowledge(std::int64_t received, std::int64_t nowMs) noexcept
    {
        const std::scoped_lock lock(mutex_);
        const std::int64_t sent = sent_.load(std::memory_order_acquire);
        if (received <= received_.load(std::memory_order_relaxed) || received > sent) return false;
        std::int64_t sentAt = -1;
        while (!pending_.empty() && pending_.front().first <= received)
        {
            sentAt = pending_.front().second;
            pending_.pop_front();
        }
        received_.store(received, std::memory_order_release);
        if (nowMs - lastAckMs_ > 3000)
        {
            sampleMs_ = 0;
            minAckMs_ = sampleMinAckMs_ = std::numeric_limits<std::int64_t>::max();
            samplePeakBytes_ = sent - received;
        }
        lastAckMs_ = nowMs;
        if (sentAt < 0 || nowMs < sentAt) return true;
        const std::int64_t ackMs = nowMs - sentAt;
        minAckMs_ = std::min(minAckMs_, ackMs);
        sampleMinAckMs_ = std::min(sampleMinAckMs_, ackMs);
        const std::int64_t elapsed = nowMs - sampleMs_;
        if (sampleMs_ && elapsed < SampleIntervalMs) return true;
        if (sampleMs_ && elapsed > 0)
        {
            const double windowMs = std::clamp(minAckMs_ * 1.35 + 50, 95.0, 500.0);
            const double target = static_cast<double>(received - sampleBytes_) * windowMs / elapsed + 32 * 1024;
            const int measured = static_cast<int>(std::clamp(target, static_cast<double>(MinBytes), static_cast<double>(maxBytes_)));
            int limit = limit_.load(std::memory_order_relaxed);
            const bool delayed = sampleMinAckMs_ > minAckMs_ + std::max<std::int64_t>(35, minAckMs_ / 2);
            if (delayed && samplePeakBytes_ >= MinBytes / 2)
            {
                limit = std::max(MinBytes, std::min(measured, limit * 85 / 100));
                holdGrowthUntil_ = nowMs + 600;
            }
            else if (!delayed && nowMs >= holdGrowthUntil_ && samplePeakBytes_ >= limit / 2)
            {
                const int growth = samplePeakBytes_ >= limit * 3 / 4 ? 32 * 1024 : 0;
                const int maxGrowth = std::max(32 * 1024, limit / 2);
                limit = std::min(maxBytes_, std::clamp(measured, limit + growth, limit + maxGrowth));
            }
            limit_.store(limit, std::memory_order_release);
        }
        queueBudgetMs_.store(static_cast<int>(std::clamp<std::int64_t>(minAckMs_ + 55, 80, 220)), std::memory_order_relaxed);
        sampleMs_ = nowMs;
        sampleBytes_ = received;
        sampleMinAckMs_ = std::numeric_limits<std::int64_t>::max();
        samplePeakBytes_ = sent - received;
        return true;
    }
}
