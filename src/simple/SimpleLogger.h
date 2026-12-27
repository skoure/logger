/**
 * @file SimpleLogger.h
 * @brief Logger implementation that writes messages to configurable sinks.
 *
 * Copyright (c) 2026 Stephen Kouretas. All Rights Reserved.
 *
 * @author Stephen Kouretas <stephen.kouretas@gmail.com>
 * @date Created: November 08, 2025
 */
#ifndef SK_SIMPLELOGGER_H
#define SK_SIMPLELOGGER_H

#include <LoggerBase.h>
#include <Sink.h>
#include <memory>
#include <string>
#include <vector>
#include <mutex>

namespace sk { namespace logger {

/**
 * @class SimpleLogger
 * @brief Logger implementation that writes formatted messages to configured sinks.
 *
 * If no sinks have been configured, append() falls back to std::clog with the
 * hardcoded default format.
 */
class SimpleLogger : public LoggerBase
{
public:
    explicit SimpleLogger(std::string name);
    ~SimpleLogger() override = default;

    std::string getName() const override { return m_name; }

    /**
     * @brief Replace all sinks with the provided list.
     * @param sinks New sink list (may be empty — falls back to clog).
     */
    void setSinks(std::vector<std::shared_ptr<Sink>> sinks);

    /**
     * @brief Return a thread-safe copy of the current sink list.
     *
     * The returned vector is detached from the logger, while the sink objects
     * remain shared. Modifying the vector or replacing the logger's sinks does
     * not affect the other vector.
     */
    std::vector<std::shared_ptr<Sink>> getSinks() const;

protected:
    void append(const LogRecord& record) override;

private:
    const std::string      m_name;
    std::vector<std::shared_ptr<Sink>> m_sinks;
    mutable std::mutex m_sinkMutex;
};

}} // namespace sk::logger

#endif // SK_SIMPLELOGGER_H
