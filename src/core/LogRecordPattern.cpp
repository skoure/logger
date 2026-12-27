/**
 * @file LogRecordPattern.cpp
 * @brief Canonical pattern renderer shared by logger output paths.
 * 
 * Copyright (c) 2026 Stephen Kouretas. All Rights Reserved.
 *
 * @author Stephen Kouretas <stephen.kouretas@gmail.com>
 * @date Created: October 18, 2026
 * 
 */
#include "LogRecordPattern.h"

#include "LoggerBase.h"
#include "LoggerUtils.h"

#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <type_traits>
#include <utility>

using namespace sk::logger;

namespace {

using Modifier = CompiledPattern::Modifier;

std::string applyModifier(std::string value, const Modifier& modifier)
{
    if (modifier.maxWidth >= 0
        && static_cast<int>(value.size()) > modifier.maxWidth)
        value = value.substr(value.size() - static_cast<std::size_t>(modifier.maxWidth));

    if (modifier.minWidth > 0
        && static_cast<int>(value.size()) < modifier.minWidth) {
        const std::size_t padding = static_cast<std::size_t>(
            modifier.minWidth - static_cast<int>(value.size()));
        if (modifier.leftAlign)
            value.append(padding, ' ');
        else
            value.insert(0, padding, ' ');
    }
    return value;
}

std::string applyFieldModifier(std::string value, const Modifier& modifier,
                               LogRecordField field,
                               const RenderOptions& options)
{
    if (!options.decorateField)
        return applyModifier(std::move(value), modifier);

    if (modifier.maxWidth >= 0
        && static_cast<int>(value.size()) > modifier.maxWidth)
        value = value.substr(value.size()
                             - static_cast<std::size_t>(modifier.maxWidth));

    if (value.empty())
        return applyModifier(std::move(value), modifier);

    const FieldDecoration decoration = options.decorateField(field, value);
    const std::size_t padding = modifier.minWidth > static_cast<int>(value.size())
        ? static_cast<std::size_t>(modifier.minWidth
                                   - static_cast<int>(value.size()))
        : 0;
    std::string result;
    result.reserve(padding + decoration.prefix.size() + value.size()
                   + decoration.suffix.size());
    if (!modifier.leftAlign)
        result.append(padding, ' ');
    result.append(decoration.prefix);
    result.append(value);
    result.append(decoration.suffix);
    if (modifier.leftAlign)
        result.append(padding, ' ');
    return result;
}

std::string threadIdToString(std::thread::id id)
{
    std::ostringstream stream;
    stream << id;
    return stream.str();
}

std::string expandDate(const std::string& format, const LogRecord& record)
{
    const auto time = std::chrono::system_clock::to_time_t(record.timestamp);
    std::tm localTime;
#ifdef _WIN32
    localtime_s(&localTime, &time);
#else
    localtime_r(&time, &localTime);
#endif
    char buffer[256];
    return std::strftime(buffer, sizeof(buffer), format.c_str(), &localTime) > 0
               ? std::string(buffer)
               : std::string();
}

struct TokenRenderer
{
    const LogRecord& record;
    std::string& output;
    const RenderOptions& options;

    void operator()(const CompiledPattern::LiteralToken& token) const
    {
        output += applyModifier(token.text, token.modifier);
    }

    void operator()(const CompiledPattern::MessageToken& token) const
    {
        output += applyFieldModifier(record.message, token.modifier,
                                     LogRecordField::Message, options);
    }

    void operator()(const CompiledPattern::LevelToken& token) const
    {
        output += applyFieldModifier(LoggerBase::levelToString(record.level),
                                     token.modifier, LogRecordField::Level,
                                     options);
    }

    void operator()(const CompiledPattern::LoggerNameToken& token) const
    {
        output += applyFieldModifier(record.loggerName, token.modifier,
                                     LogRecordField::LoggerName, options);
    }

    void operator()(const CompiledPattern::ThreadIdToken& token) const
    {
        output += applyFieldModifier(threadIdToString(record.threadId),
                                     token.modifier, LogRecordField::ThreadId,
                                     options);
    }

    void operator()(const CompiledPattern::ThreadNameToken& token) const
    {
        output += applyFieldModifier(record.threadName, token.modifier,
                                     LogRecordField::ThreadName, options);
    }

    void operator()(const CompiledPattern::MarkerToken& token) const
    {
        output += applyFieldModifier(
            renderMarkerNames(record.markers, token.options), token.modifier,
            LogRecordField::Markers, options);
    }

    void operator()(const CompiledPattern::DateToken& token) const
    {
        output += applyFieldModifier(expandDate(token.format, record),
                                     token.modifier, LogRecordField::Timestamp,
                                     options);
    }

    void operator()(const CompiledPattern::NewlineToken&) const
    {
        output += eol;
    }
};

} // namespace

std::string LogRecordPattern::render(const CompiledPattern& compiledPattern,
                                     const LogRecord& record,
                                     const RenderOptions& options)
{
    std::string result;
    result.reserve(compiledPattern.getPattern().size() * 2);

    for (const CompiledPattern::Token& token : compiledPattern.tokens())
        std::visit(TokenRenderer{record, result, options}, token);
    return result;
}