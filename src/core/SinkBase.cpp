/**
 * @file SinkBase.cpp
 * @brief Shared filtering and formatting behavior for configured sinks.
 *
 * Copyright (c) 2026 Stephen Kouretas. All Rights Reserved.
 *
 * @author Stephen Kouretas <stephen.kouretas@gmail.com>
 * @date Created: December 27, 2026
 */
#include "SinkBase.h"

#include "FilterEvaluator.h"
#include "LogRecordPattern.h"

#include <utility>

namespace {

const sk::logger::CompiledPattern& defaultPattern()
{
    static const sk::logger::CompiledPattern pattern("%p [%c] %m%n");
    return pattern;
}

sk::logger::CompiledPattern effectivePattern(std::string pattern)
{
    if (pattern.empty())
        return defaultPattern();
    return sk::logger::CompiledPattern(std::move(pattern));
}

} // namespace

namespace sk::logger {

SinkBase::SinkBase(std::string pattern,
                   std::optional<Logger::Level> level,
                   std::vector<std::shared_ptr<const Filter>> filters)
    : level_(level), filters_(std::move(filters)),
      compiledPattern_(effectivePattern(std::move(pattern)))
{
}

void SinkBase::write(const LogRecord& record,
                     std::optional<Logger::Level> flushOn)
{
    const std::lock_guard<std::mutex> lock(mutex_);
    if (level_.has_value() && record.level > *level_)
        return;
    if (!FilterEvaluator::passesAll(filters_, record))
        return;

    const std::string rendered = renderRecord(compiledPattern_, record);
    writeOutput(record, rendered);
    if (flushOn.has_value() && record.level <= *flushOn)
        flushOutput();
}

std::string SinkBase::renderRecord(const CompiledPattern& pattern,
                                   const LogRecord& record) const
{
    return LogRecordPattern::render(pattern, record);
}

void SinkBase::flush()
{
    const std::lock_guard<std::mutex> lock(mutex_);
    flushOutput();
}

} // namespace sk::logger
