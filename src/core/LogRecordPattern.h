/**
 * @file LogRecordPattern.h
 * @brief Renders canonical patterns using a LogRecord.
 * 
 * Copyright (c) 2026 Stephen Kouretas. All Rights Reserved.
 *
 * @author Stephen Kouretas <stephen.kouretas@gmail.com>
 * @date Created: October 18, 2026
 */
#ifndef SK_LOG_RECORD_PATTERN_H
#define SK_LOG_RECORD_PATTERN_H

#include "CompiledPattern.h"

#include <LogRecord.h>

#include <functional>
#include <string>
#include <string_view>

namespace sk { namespace logger {

/**
 * @brief Semantic record field represented by a compiled pattern token.
 *
 * Literal and newline tokens are not record fields and are not decorated.
 */
enum class LogRecordField
{
    Level,
    Message,
    LoggerName,
    ThreadId,
    ThreadName,
    Markers,
    Timestamp
};

/** @brief Text surrounding a rendered record field without replacing it. */
struct FieldDecoration
{
    std::string prefix;
    std::string suffix;
};

/** @brief Optional field decorations applied during pattern rendering. */
struct RenderOptions
{
    /**
     * @brief Return decoration surrounding a field's rendered value.
     * @param field Semantic field identified by the compiled token.
     * @param value Unstyled field value after truncation, before alignment padding.
     */
    std::function<FieldDecoration(LogRecordField, std::string_view)>
        decorateField;
};

class LogRecordPattern {
public:
    /**
     * @brief Render a compiled canonical pattern against a log record.
     * @param pattern Compiled pattern to render.
     * @param record Record providing pattern values.
     * @param options Optional semantic field decorations. Alignment padding is
     *        kept outside the returned decoration.
     * @return Rendered log line.
     */
    static std::string render(const CompiledPattern& pattern,
                              const LogRecord& record,
                              const RenderOptions& options = {});

private:
    LogRecordPattern() = delete;
    ~LogRecordPattern() = delete;
};

}} // namespace sk::logger

#endif // SK_LOG_RECORD_PATTERN_H