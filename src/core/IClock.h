/**
 * @file IClock.h
 * @brief Internal clock abstraction for deterministic time and waiting.
 *
 * Copyright (c) 2026 Stephen Kouretas. All Rights Reserved.
 *
 * @author Stephen Kouretas <stephen.kouretas@gmail.com>
 * @date Created: December 12, 2026
 */
#ifndef SK_LOGGER_ICLOCK_H
#define SK_LOGGER_ICLOCK_H

#include <chrono>
#include <functional>

namespace sk { namespace logger {

/**
 * @class IClock
 * @brief Abstract clock and interruptible wait primitive.
 *
 * Allows production code to use std::chrono::steady_clock while unit tests
 * inject a FakeClock with deterministic time progression.
 * This header is internal (not part of the public API).
 */
class IClock
{
public:
    using time_point = std::chrono::steady_clock::time_point;
    using duration   = std::chrono::steady_clock::duration;

    virtual ~IClock() = default;

    /** @brief Return the current monotonic time point. */
    virtual time_point now() const = 0;

    /**
     * @brief Block until @p deadline is reached or @p wakePredicate returns true.
     *
     * @param deadline      Target monotonic time point to wait until.
     * @param wakePredicate Predicate checked before waiting and on wakeups.
     * @return True if @p wakePredicate returned true, false if @p deadline elapsed.
     */
    virtual bool waitUntil(time_point deadline,
                           const std::function<bool()>& wakePredicate) = 0;

    /** @brief Wake all threads currently blocked in waitUntil(). */
    virtual void wakeAll() = 0;
};

}} // namespace sk::logger

#endif // SK_LOGGER_ICLOCK_H
