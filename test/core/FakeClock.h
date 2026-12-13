/**
 * @file FakeClock.h
 * @brief Deterministic fake IClock implementation for wall-clock-free unit tests.
 *
 * Copyright (c) 2026 Stephen Kouretas. All Rights Reserved.
 *
 * @author Stephen Kouretas <stephen.kouretas@gmail.com>
 * @date Created: December 12, 2026
 */
#ifndef SK_LOGGER_TEST_FAKE_CLOCK_H
#define SK_LOGGER_TEST_FAKE_CLOCK_H

#include <IClock.h>
#include <condition_variable>
#include <cstddef>
#include <mutex>

namespace sk { namespace logger { namespace test {

/**
 * @class FakeClock
 * @brief Manually controlled IClock for deterministic unit testing.
 *
 * Tests advance time explicitly via advance() without relying on wall-clock
 * sleeps, and synchronize with the monitor thread via waitForWaiter().
 */
class FakeClock final : public IClock
{
public:
    explicit FakeClock(time_point initialTime = time_point(std::chrono::seconds(1000)))
        : m_now(initialTime)
    {
    }

    time_point now() const override
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_now;
    }

    bool waitUntil(time_point deadline,
                   const std::function<bool()>& wakePredicate) override
    {
        std::unique_lock<std::mutex> lock(m_mutex);
        if (wakePredicate() || m_now >= deadline)
            return wakePredicate();

        ++m_waiterCount;
        m_waiterCv.notify_all();
        m_cv.wait(lock, [this, &deadline, &wakePredicate]() {
            return wakePredicate() || m_now >= deadline;
        });
        --m_waiterCount;
        m_waiterCv.notify_all();
        return wakePredicate();
    }

    void wakeAll() override
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_cv.notify_all();
    }

    /** @brief Block until at least one thread is waiting in waitUntil(). */
    void waitForWaiter() const
    {
        std::unique_lock<std::mutex> lock(m_mutex);
        m_waiterCv.wait(lock, [this]() { return m_waiterCount > 0; });
    }

    /** @brief Advance the fake clock by @p delta and wake waiting threads. */
    void advance(duration delta)
    {
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_now += delta;
        }
        m_cv.notify_all();
    }

    std::size_t waiterCount() const
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_waiterCount;
    }

private:
    mutable std::mutex              m_mutex;
    mutable std::condition_variable m_cv;
    mutable std::condition_variable m_waiterCv;
    time_point                      m_now;
    std::size_t                     m_waiterCount{0};
};

}}} // namespace sk::logger::test

#endif // SK_LOGGER_TEST_FAKE_CLOCK_H
