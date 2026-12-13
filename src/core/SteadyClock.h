/**
 * @file SteadyClock.h
 * @brief Production IClock implementation backed by std::chrono::steady_clock.
 *
 * Copyright (c) 2026 Stephen Kouretas. All Rights Reserved.
 *
 * @author Stephen Kouretas <stephen.kouretas@gmail.com>
 * @date Created: December 12, 2026
 */
#ifndef SK_LOGGER_STEADY_CLOCK_H
#define SK_LOGGER_STEADY_CLOCK_H

#include <IClock.h>
#include <condition_variable>
#include <mutex>

namespace sk { namespace logger {

/**
 * @class SteadyClock
 * @brief Wall-monotonic IClock implementation using std::chrono::steady_clock.
 */
class SteadyClock final : public IClock
{
public:
    time_point now() const override
    {
        return std::chrono::steady_clock::now();
    }

    bool waitUntil(time_point deadline,
                   const std::function<bool()>& wakePredicate) override
    {
        std::unique_lock<std::mutex> lock(m_mutex);
        return m_cv.wait_until(lock, deadline, wakePredicate);
    }

    void wakeAll() override
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_cv.notify_all();
    }

private:
    std::mutex              m_mutex;
    std::condition_variable m_cv;
};

}} // namespace sk::logger

#endif // SK_LOGGER_STEADY_CLOCK_H
