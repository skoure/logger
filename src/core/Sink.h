/**
 * @file Sink.h
 * @brief Internal interface for configured record sinks.
 *
 * Copyright (c) 2026 Stephen Kouretas. All Rights Reserved.
 *
 * @author Stephen Kouretas <stephen.kouretas@gmail.com>
 * @date Created: December 27, 2026
 */
#ifndef SK_SINK_H
#define SK_SINK_H

#include <LogRecord.h>
#include <logger/Logger.h>

#include <optional>

namespace sk { namespace logger {

/**
 * @brief Interface for sinks that accept configured log records.
 */
class Sink
{
public:
    /** @brief Destroy the sink. */
    virtual ~Sink() = default;

    /**
     * @brief Apply sink policy and write one log record if accepted.
     * @param record Record to evaluate and write.
     * @param flushOn Logger flush threshold for this record; nullopt disables
     *                threshold-based flushing.
     */
    virtual void write(const LogRecord& record,
                       std::optional<Logger::Level> flushOn) = 0;

    /** @brief Flush buffered output. */
    virtual void flush() = 0;
};

}} // namespace sk::logger

#endif // SK_SINK_H
