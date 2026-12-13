/**
 * @file Log4CxxLogger.cpp
 * @brief Logger implementation that delegates logging to Apache Log4cxx.
 *
 * Copyright (c) 2025 Stephen Kouretas. All Rights Reserved.
 *
 * @author Stephen Kouretas <stephen.kouretas@gmail.com>
 * @date Created: November 08, 2025
 */
#include <Log4CxxLogger.h>
#include <LoggerBase.h>
#include <LoggerUtils.h>
#include <log4cxx/mdc.h>
#include <log4cxx/writerappender.h>

using namespace sk::logger;

Log4CxxLogger::Log4CxxLogger(std::string name)
{
    m_name = std::move(name);
    // "root" in our hierarchy corresponds to log4cxx's actual root logger,
    // not a named logger called "root".  getRootLogger() is the top of the
    // log4cxx name-based inheritance chain, so all descendant loggers
    // inherit its level and appenders via additivity.
    if (m_name == "root")
        m_pLogger = log4cxx::Logger::getRootLogger();
    else
        m_pLogger = log4cxx::Logger::getLogger(m_name);
}

Log4CxxLogger::~Log4CxxLogger()
{
}

Logger::Level Log4CxxLogger::getLevel() const
{
    // Use getEffectiveLevel() so we always return a valid level, walking
    // up log4cxx's native hierarchy if this logger has no explicit level.
    log4cxx::LevelPtr levelPtr = m_pLogger->getEffectiveLevel();
    if      (levelPtr == log4cxx::Level::getFatal()) return Level::Fatal;
    else if (levelPtr == log4cxx::Level::getError()) return Level::Error;
    else if (levelPtr == log4cxx::Level::getWarn())  return Level::Warn;
    else if (levelPtr == log4cxx::Level::getInfo())  return Level::Info;
    else if (levelPtr == log4cxx::Level::getDebug()) return Level::Debug;
    else if (levelPtr == log4cxx::Level::getTrace()) return Level::Trace;
    return Level::Info;
}

log4cxx::LevelPtr Log4CxxLogger::toLog4CxxLevel(Level level)
{
    switch (level)
    {
    case Level::Fatal: return log4cxx::Level::getFatal();
    case Level::Error: return log4cxx::Level::getError();
    case Level::Warn:  return log4cxx::Level::getWarn();
    case Level::Info:  return log4cxx::Level::getInfo();
    case Level::Debug: return log4cxx::Level::getDebug();
    case Level::Trace: return log4cxx::Level::getTrace();
    default:           return log4cxx::Level::getInfo();
    }
}

void Log4CxxLogger::setLevel(Level level)
{
    m_pLogger->setLevel(toLog4CxxLevel(level));
}

void Log4CxxLogger::clearLevel()
{
    // Setting to null reverts to log4cxx's native hierarchy inheritance.
    m_pLogger->setLevel(nullptr);
}

bool Log4CxxLogger::isLevelExplicitlySet() const
{
    // A null level pointer means the logger is inheriting from its parent.
    return m_pLogger->getLevel() != nullptr;
}

void Log4CxxLogger::setAdditivity(bool additivity)
{
    if (m_pLogger)
        m_pLogger->setAdditivity(additivity);
}

bool Log4CxxLogger::getAdditivity() const
{
    return m_pLogger ? m_pLogger->getAdditivity() : true;
}

void Log4CxxLogger::append(const LogRecord& record)
{
    // When flush_on is configured, set immediateFlush on each WriterAppender
    // before the write.  log4cxx defaults to immediateFlush=true, so we must
    // set it to false for below-threshold writes as well to achieve selective
    // buffering.  Must be done before the LOG4CXX_* macro, not after.
    auto flushOn = getFlushOn();
    if (flushOn.has_value())
    {
        const bool shouldFlush = record.level <= *flushOn;
        auto appenders = m_pLogger->getAllAppenders();
        for (const log4cxx::AppenderPtr& appender : appenders)
        {
            auto* wa = dynamic_cast<log4cxx::WriterAppender*>(appender.get());
            if (wa) wa->setImmediateFlush(shouldFlush);
        }
    }
    else
    {
        auto appenders = m_pLogger->getAllAppenders();
        for (const log4cxx::AppenderPtr& appender : appenders)
        {
            auto* wa = dynamic_cast<log4cxx::WriterAppender*>(appender.get());
            if (wa) wa->setImmediateFlush(true);
        }
    }

    // Populate the log4cxx MDC with the configured level name so that %X{level}
    // in a PatternLayout can render the application-supplied level string.
    log4cxx::MDC::put("level", LoggerBase::levelToString(record.level));

    // Keep the conventional marker MDC value available to native log4cxx
    // appenders. Library %M patterns use the per-token values populated below.
    const std::string markerText = joinMarkerNames(record.markers);
    const bool hasMarker = !markerText.empty();
    if (hasMarker)
        log4cxx::MDC::put("marker", markerText);

    std::vector<std::string> markerNames;
    markerNames.reserve(record.markers.size());
    for (const Marker* marker : record.markers)
    {
        if (marker)
            markerNames.push_back(marker->getName());
    }
    log4cxx::MDC::put("__sk_logger_marker_count", std::to_string(markerNames.size()));
    for (std::size_t i = 0; i < markerNames.size(); ++i)
    {
        const std::string key = "__sk_logger_marker_" + std::to_string(i);
        log4cxx::MDC::put(key, markerNames[i]);
    }

    switch (record.level)
    {
    case Level::Fatal: LOG4CXX_FATAL(m_pLogger, record.message); break;
    case Level::Error: LOG4CXX_ERROR(m_pLogger, record.message); break;
    case Level::Warn:  LOG4CXX_WARN (m_pLogger, record.message); break;
    case Level::Info:  LOG4CXX_INFO (m_pLogger, record.message); break;
    case Level::Debug: LOG4CXX_DEBUG(m_pLogger, record.message); break;
    case Level::Trace: LOG4CXX_TRACE(m_pLogger, record.message); break;
    }

    if (hasMarker)
        log4cxx::MDC::remove("marker");
    for (std::size_t i = 0; i < markerNames.size(); ++i)
    {
        const std::string key = "__sk_logger_marker_" + std::to_string(i);
        log4cxx::MDC::remove(key);
    }
    log4cxx::MDC::remove("__sk_logger_marker_count");
    log4cxx::MDC::remove("level");
}
