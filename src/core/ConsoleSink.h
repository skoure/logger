/**
 * @file ConsoleSink.h
 * @brief Console ostream sink with optional ANSI level coloring.
 *
 * Copyright (c) 2026 Stephen Kouretas. All Rights Reserved.
 *
 * @author Stephen Kouretas <stephen.kouretas@gmail.com>
 * @date Created: December 27, 2026
 */
#ifndef SK_CONSOLE_SINK_H
#define SK_CONSOLE_SINK_H

#include <OstreamSink.h>

namespace sk { namespace logger {

/** @brief Ostream sink that can colorize console records by severity. */
class ConsoleSink : public OstreamSink
{
public:
    /**
     * @brief Create a console sink.
     * @param stream Destination stream; must not be null.
     * @param pattern Canonical log pattern.
     * @param level Optional maximum accepted severity.
     * @param filters Filters that must all accept a record.
     * @param color Whether to colorize only the rendered level text.
     */
    ConsoleSink(std::shared_ptr<std::ostream> stream, std::string pattern,
                std::optional<Logger::Level> level = std::nullopt,
                std::vector<std::shared_ptr<const Filter>> filters = {},
                bool color = false);

    /**
     * @brief Return whether ANSI color output is enabled.
     * @return True when records are wrapped in ANSI color sequences.
     */
    bool isColor() const { return color_; }

protected:
    std::string renderRecord(const CompiledPattern& pattern,
                             const LogRecord& record) const override;

private:
    const bool color_;
};

}} // namespace sk::logger

#endif // SK_CONSOLE_SINK_H
