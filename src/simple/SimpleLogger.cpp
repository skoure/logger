/**
 * @file SimpleLogger.cpp
 * @brief Logger implementation that writes formatted messages to configurable sinks.
 *
 * Copyright (c) 2026 Stephen Kouretas. All Rights Reserved.
 *
 * @author Stephen Kouretas <stephen.kouretas@gmail.com>
 * @date Created: November 08, 2025
 */
#include <SimpleLogger.h>
#include <OstreamSink.h>
#include <iostream>
#include <memory>
#include <utility>

using namespace sk::logger;

namespace {

const std::shared_ptr<Sink>& defaultClogSink()
{
    static const std::shared_ptr<Sink> sink = std::make_shared<OstreamSink>(
        std::shared_ptr<std::ostream>(
            &std::clog, [](std::ostream*) { /* std::clog has static lifetime. */ }),
        "");
    return sink;
}

} // namespace

SimpleLogger::SimpleLogger(std::string name)
    : m_name(std::move(name))
{
}

void SimpleLogger::setSinks(std::vector<std::shared_ptr<Sink>> sinks)
{
    std::scoped_lock<std::mutex> lock(m_sinkMutex);
    m_sinks = std::move(sinks);
}

std::vector<std::shared_ptr<Sink>> SimpleLogger::getSinks() const
{
    std::scoped_lock<std::mutex> lock(m_sinkMutex);
    return m_sinks;
}

void SimpleLogger::append(const LogRecord& record)
{
    const auto sinks = getSinks();

    if (sinks.empty())
    {
        defaultClogSink()->write(record, getFlushOn());
        return;
    }

    const auto flushOn = getFlushOn();
    for (const auto& sink : sinks)
        if (sink)
            sink->write(record, flushOn);
}
