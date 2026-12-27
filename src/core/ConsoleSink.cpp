/**
 * @file ConsoleSink.cpp
 * @brief Console ostream sink with optional ANSI level coloring.
 *
 * Copyright (c) 2026 Stephen Kouretas. All Rights Reserved.
 *
 * @author Stephen Kouretas <stephen.kouretas@gmail.com>
 * @date Created: December 27, 2026
 */
#include "ConsoleSink.h"

#include <string>
#include <utility>

namespace {

const char* levelToAnsiCode(sk::logger::Logger::Level level)
{
    using sk::logger::Logger;
    switch (level)
    {
    case Logger::Level::Fatal: return "\x1b[35m";
    case Logger::Level::Error: return "\x1b[31m";
    case Logger::Level::Warn:  return "\x1b[33m";
    case Logger::Level::Info:  return "\x1b[32m";
    case Logger::Level::Debug: return "\x1b[36m";
    case Logger::Level::Trace: return "\x1b[34m";
    default:                   return "";
    }
}

} // namespace

namespace sk::logger {

ConsoleSink::ConsoleSink(std::shared_ptr<std::ostream> stream,
                         std::string pattern,
                         std::optional<Logger::Level> level,
                         std::vector<std::shared_ptr<const Filter>> filters,
                         bool color)
    : OstreamSink(std::move(stream), std::move(pattern), level,
                  std::move(filters)),
      color_(color)
{
}

void ConsoleSink::writeOutput(const LogRecord& record, std::string_view rendered)
{
    if (!color_)
    {
        OstreamSink::writeOutput(record, rendered);
        return;
    }

    const std::string colored = std::string(levelToAnsiCode(
        record.level)) + std::string(rendered) + "\x1b[0m";
    OstreamSink::writeOutput(record, colored);
}

} // namespace sk::logger
