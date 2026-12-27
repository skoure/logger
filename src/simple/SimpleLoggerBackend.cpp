/**
 * @file SimpleLoggerBackend.cpp
 * @brief ILoggerBackend implementation for the SimpleLogger backend.
 *
 * Copyright (c) 2026 Stephen Kouretas. All Rights Reserved.
 *
 * @author Stephen Kouretas <stephen.kouretas@gmail.com>
 * @date Created: March 21, 2026
 */
#include <SimpleLoggerBackend.h>
#include <SimpleLogger.h>
#include <SimpleSinkFactory.h>
#include <LoggerFactoryImpl.h>

#include <memory>
#include <utility>

using namespace sk::logger;

namespace {
    const bool s_registered = []() {
        LoggerFactoryImpl::getInstance().setBackend(std::make_unique<SimpleLoggerBackend>());
        return true;
    }();
}

LoggerBasePtr SimpleLoggerBackend::createLogger(const std::string& name)
{
    return std::make_shared<SimpleLogger>(name);
}
   
void SimpleLoggerBackend::applyParentSinks(LoggerPtr child, LoggerPtr parent)
{
    auto childSimple  = std::dynamic_pointer_cast<SimpleLogger>(child);
    auto parentSimple = std::dynamic_pointer_cast<SimpleLogger>(parent);

    // 1. Guard conditions
    if (!childSimple || !parentSimple || !childSimple->getAdditivity()) {
        return;
    }

    // 2. Fetch thread-safe copies of the current sinks
    const auto childSinks  = childSimple->getSinks();
    const auto parentSinks = parentSimple->getSinks();

    // 3. Create a combined buffer and allocate memory upfront
    std::vector<std::shared_ptr<Sink>> combinedSinks;
    combinedSinks.reserve(childSinks.size() + parentSinks.size());

    // 4. Merge child sinks first, then parent sinks
    combinedSinks.insert(combinedSinks.end(), childSinks.begin(), childSinks.end());
    combinedSinks.insert(combinedSinks.end(), parentSinks.begin(), parentSinks.end());

    // 5. Replace the child's sinks entirely via the setter
    childSimple->setSinks(std::move(combinedSinks)); 
}
        


void SimpleLoggerBackend::configureLogger(LoggerPtr loggerPtr,
                                           const std::vector<SinkConfig>& sinks)
{
    if (sinks.empty()) return;

    auto* sl = dynamic_cast<SimpleLogger*>(loggerPtr.get());
    if (!sl) return;

    std::vector<std::shared_ptr<Sink>> simpleSinks;
    simpleSinks.reserve(sinks.size());

    for (const SinkConfig& sc : sinks)
    {
        auto sink = SimpleSinkFactory::create(sc);
        if (sink)
            simpleSinks.emplace_back(std::move(sink));
    }

    sl->setSinks(std::move(simpleSinks));
}

void SimpleLoggerBackend::clearSinks(LoggerPtr logger)
{
    auto* sl = dynamic_cast<SimpleLogger*>(logger.get());
    if (sl) sl->setSinks({});
}

void sk::logger::useSimpleLoggerBackend()
{
    LoggerFactoryImpl::getInstance().setBackend(std::make_unique<SimpleLoggerBackend>());
}
