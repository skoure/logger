/**
 * @file LoggerBase.h
 * @brief Concrete base class providing level management and the format-and-dispatch pipeline.
 *
 * Copyright (c) 2026 Stephen Kouretas. All Rights Reserved.
 *
 * @author Stephen Kouretas <stephen.kouretas@gmail.com>
 * @date Created: March 21, 2026
 */
#ifndef SK_LOGGER_BASE_H
#define SK_LOGGER_BASE_H

#include <logger/Logger.h>
#include <logger/LevelNames.h>
#include <LogRecord.h>
#include <atomic>
#include <memory>
#include <optional>
#include <stdarg.h>

namespace sk { namespace logger {

/**
 * @class LoggerBase
 * @brief Implements level management and all public Logger log methods in terms of a single append() hook.
 *
 * Provides:
 *   - Hierarchical level inheritance: getLevel() walks up the parent chain if no explicit
 *     level has been set on this logger. setLevel() / clearLevel() manage the explicit marker.
 *   - Additivity flag.
 *   - All isXxxEnabled() checks via getLevel().
 *   - printf-style message formatting and LogRecord dispatch for all log methods.
 *
 * Subclasses only need to implement:
 *   - getName()
 *   - append(const LogRecord&) — the backend write operation
 *
 * Backends that manage level natively (e.g. Log4CxxLogger) override getLevel(),
 * setLevel(), clearLevel(), and isLevelExplicitlySet() to delegate to their own
 * internal state.
 */
class LoggerBase : public Logger
{
public:
    // --- Level management (Logger overrides) ---

    Level getLevel() const override;
    void  setLevel(Level level) override;
    void  clearLevel() override;
    bool  isLevelExplicitlySet() const override;

    // --- Flush threshold (Logger overrides) ---

    void setFlushOn(Level level) override;
    void clearFlushOn() override;
    std::optional<Level> getFlushOn() const override;

    // --- Additivity flag (internal; not part of public Logger API) ---

    virtual void setAdditivity(bool additivity);
    virtual bool getAdditivity() const;

    // --- Level checks (Logger overrides) ---

    bool isFatalEnabled() const override;
    bool isErrorEnabled() const override;
    bool isWarnEnabled()  const override;
    bool isInfoEnabled()  const override;
    bool isDebugEnabled() const override;
    bool isTraceEnabled() const override;

    // --- Concrete implementations of Logger's pure virtual log methods ---

    void fatal(const char* fmt, ...) override;
    void error(const char* fmt, ...) override;
    void warn (const char* fmt, ...) override;
    void info (const char* fmt, ...) override;
    void debug(const char* fmt, ...) override;
    void trace(const char* fmt, ...) override;

    void error(const char* msg, const std::exception& ex) override;
    void fatal(const char* msg, const std::exception& ex) override;

    // --- Marker overloads ---

    void fatal(const Marker& marker, const char* fmt, ...) override;
    void error(const Marker& marker, const char* fmt, ...) override;
    void warn (const Marker& marker, const char* fmt, ...) override;
    void info (const Marker& marker, const char* fmt, ...) override;
    void debug(const Marker& marker, const char* fmt, ...) override;
    void trace(const Marker& marker, const char* fmt, ...) override;

    void error(const Marker& marker, const char* msg,
               const std::exception& ex) override;
    void fatal(const Marker& marker, const char* msg,
               const std::exception& ex) override;

    // --- Multi-marker overloads ---

    void fatal(const MarkerList& markers, const char* fmt, ...) override;
    void error(const MarkerList& markers, const char* fmt, ...) override;
    void warn (const MarkerList& markers, const char* fmt, ...) override;
    void info (const MarkerList& markers, const char* fmt, ...) override;
    void debug(const MarkerList& markers, const char* fmt, ...) override;
    void trace(const MarkerList& markers, const char* fmt, ...) override;

    void error(const MarkerList& markers, const char* msg,
               const std::exception& ex) override;
    void fatal(const MarkerList& markers, const char* msg,
               const std::exception& ex) override;

    /**
     * @brief Converts a Level value to the currently configured name string.
     *
     * Returns the name from the active LevelNames table (see setLevelNames()).
     * Defaults to uppercase abbreviations: "FATAL", "ERROR", "WARN", "INFO",
     * "DEBUG", "TRACE".
     *
     * @param level The log level.
     * @return Pointer to the name string. Lifetime is governed by the LevelNames
     *         table — callers must not cache this pointer across setLevelNames() calls.
     */
    static const char* levelToString(Level level);

    /**
     * @brief Replace the global level name table used by all three backends.
     *
     * Call once at program startup, before any logging takes place. The strings
     * pointed to by @p names must outlive all subsequent logging calls.
     *
     * @param names Struct containing a name string for each of the six levels.
     */
    static void setLevelNames(const LevelNames& names);

    /**
     * @brief Returns a const reference to the currently active level name table.
     * @return Reference to the active LevelNames struct.
     */
    static const LevelNames& getLevelNames();

    /**
     * @brief Sets the parent logger used for level inheritance.
     *
     * The parent is held as a weak_ptr to avoid ownership cycles.
     *
     * @param parent Weak reference to the parent logger.
     */
    virtual void setParent(std::weak_ptr<Logger> parent);

    /**
     * @brief Delivers a fully-formed LogRecord to the backend.
     *
     * Called by logImpl() after the message has been formatted and the
     * LogRecord populated. Implementations should write or forward the
     * record without any further formatting of level/name/message.
     *
     * Public so that ProxyLogger can forward records to a delegate backend
     * logger of a different subclass type (C++ protected access rules prevent
     * calling a protected method on a sibling-derived object).
     *
     * @param record The log record to append.
     */
    virtual void append(const LogRecord& record) = 0;

protected:
	std::weak_ptr<Logger> m_parent;

private:
    static constexpr int kUnsetLevel = -1;
    static LevelNames     s_levelNames;

    std::atomic<int>      m_levelState{kUnsetLevel};
    std::atomic<int>      m_flushOnState{kUnsetLevel};
    std::atomic<bool>     m_additivity{true};

    /**
     * @brief Formats the message, builds a LogRecord, and calls append().
     * @param level Severity level for this event.
     * @param fmt   printf-style format string.
     * @param args  va_list for the format arguments.
     */
    void logImpl(Level level, const char* fmt, va_list args);

    /**
     * @brief Like logImpl() but also sets record.markers from @p markers.
     * @param level   Severity level for this event.
     * @param markers Markers to attach to the log record.
     * @param fmt     printf-style format string.
     * @param args    va_list for the format arguments.
     */
    void logImplWithMarkers(Level level, const std::vector<const Marker*>& markers,
                            const char* fmt, va_list args);
};

/**
 * @typedef LoggerBasePtr
 * @brief Shared pointer type for LoggerBase instances.
 *
 * Used internally for backend logger creation, where the concrete type is
 * known to be a LoggerBase subclass. Prefer this over LoggerPtr in internal
 * APIs to avoid unnecessary casts.
 */
typedef std::shared_ptr<LoggerBase> LoggerBasePtr;

}} // namespace sk::logger

#endif // SK_LOGGER_BASE_H
