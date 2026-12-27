/**
 * @file GlobalOstreamSink.cpp
 * @brief Thread-safe global ostream sink registration and dispatch.
 * 
 * Copyright (c) 2026 Stephen Kouretas. All Rights Reserved.
 *
 * @author Stephen Kouretas <stephen.kouretas@gmail.com>
 * @date Created: October 18, 2026
 */
#include "GlobalOstreamSink.h"

#include "OstreamSink.h"

#include <mutex>
#include <stdexcept>
#include <utility>

namespace sk { namespace logger {
namespace {

std::mutex& registryMutex()
{
    static std::mutex mutex;
    return mutex;
}

std::vector<std::shared_ptr<Sink>>& registry()
{
    static std::vector<std::shared_ptr<Sink>> sinks;
    return sinks;
}

} // namespace

void addGlobalOstreamSink(std::ostream& stream, std::string pattern,
                          std::vector<std::shared_ptr<const Filter>> filters,
                          Logger::Level level)
{
    for (const auto& filter : filters)
    {
        if (!filter)
            throw std::invalid_argument(
                "Global ostream sink cannot contain a null filter");
    }

    auto streamPtr = std::shared_ptr<std::ostream>(
        &stream, [](std::ostream*) { /* The API does not take ownership. */ });
    auto sink = std::make_shared<OstreamSink>(
        std::move(streamPtr), std::move(pattern), level, std::move(filters));
    std::lock_guard<std::mutex> lock(registryMutex());
    registry().push_back(std::move(sink));
}

void clearGlobalOstreamSinks()
{
    std::lock_guard<std::mutex> lock(registryMutex());
    registry().clear();
}

void dispatchGlobalOstreamSinks(const LogRecord& record,
                               std::optional<Logger::Level> flushOn)
{
    std::vector<std::shared_ptr<Sink>> sinks;
    {
        std::lock_guard<std::mutex> lock(registryMutex());
        sinks = registry();
    }
    for (const auto& sink : sinks)
        sink->write(record, flushOn);
}

}} // namespace sk::logger