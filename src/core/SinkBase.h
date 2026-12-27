/**
 * @file SinkBase.h
 * @brief Shared filtering and formatting behavior for configured sinks.
 *
 * Copyright (c) 2026 Stephen Kouretas. All Rights Reserved.
 *
 * @author Stephen Kouretas <stephen.kouretas@gmail.com>
 * @date Created: December 27, 2026
 */
#ifndef SK_SINK_BASE_H
#define SK_SINK_BASE_H

#include <CompiledPattern.h>
#include <Sink.h>
#include <logger/Filter.h>

#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace sk { namespace logger {

/**
 * @brief Implements common level, filter, formatting, and synchronization policy.
 *
 * Derived sinks only implement output-specific writing and flushing.
 */
class SinkBase : public Sink
{
public:
    /**
     * @brief Apply filtering and formatting, then write an accepted record.
     * @param record Record to evaluate and write.
     * @param flushOn Logger flush threshold for this record.
     */
    void write(const LogRecord& record,
               std::optional<Logger::Level> flushOn) final;

    /** @brief Flush this sink's output. */
    void flush() final;

    /** @brief Return the configured level threshold. */
    std::optional<Logger::Level> getLevel() const { return level_; }

    /** @brief Return the filters applied to records. */
    const std::vector<std::shared_ptr<const Filter>>& getFilters() const
    {
        return filters_;
    }

    /** @brief Return the canonical log pattern. */
    const std::string& getPattern() const { return compiledPattern_.getPattern(); }

protected:
    /**
     * @brief Configure shared record behavior.
     * @param pattern Canonical log pattern.
     * @param level Optional maximum accepted severity.
     * @param filters Filters that must all accept a record.
     */
    SinkBase(std::string pattern,
             std::optional<Logger::Level> level,
             std::vector<std::shared_ptr<const Filter>> filters);

    /** @brief Write a fully formatted record to the concrete destination. */
    virtual void writeOutput(const LogRecord& record,
                             std::string_view rendered) = 0;

    /** @brief Render a record before passing it to the concrete output. */
    virtual std::string renderRecord(const CompiledPattern& pattern,
                                     const LogRecord& record) const;

    /** @brief Flush the concrete destination. */
    virtual void flushOutput() = 0;

private:
    const std::optional<Logger::Level> level_;
    const std::vector<std::shared_ptr<const Filter>> filters_;
    const CompiledPattern compiledPattern_;
    std::mutex mutex_;
};

}} // namespace sk::logger

#endif // SK_SINK_BASE_H
