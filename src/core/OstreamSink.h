/**
 * @file OstreamSink.h
 * @brief Configured sink that writes records to an ostream.
 *
 * Copyright (c) 2026 Stephen Kouretas. All Rights Reserved.
 *
 * @author Stephen Kouretas <stephen.kouretas@gmail.com>
 * @date Created: December 27, 2026
 */
#ifndef SK_OSTREAM_SINK_H
#define SK_OSTREAM_SINK_H

#include <SinkBase.h>

#include <memory>
#include <ostream>

namespace sk { namespace logger {

/** @brief Writes formatted records to a shared ostream. */
class OstreamSink : public SinkBase
{
public:
    /**
     * @brief Create an ostream sink with the supplied record policy.
     * @param stream Destination stream; must not be null.
     * @param pattern Canonical log pattern.
     * @param level Optional maximum accepted severity.
     * @param filters Filters that must all accept a record.
     * @throws std::invalid_argument if stream is null.
     */
    OstreamSink(std::shared_ptr<std::ostream> stream, std::string pattern,
                std::optional<Logger::Level> level = std::nullopt,
                std::vector<std::shared_ptr<const Filter>> filters = {});

protected:
    void writeOutput(const LogRecord& record, std::string_view rendered) override;
    void flushOutput() override;

private:
    std::shared_ptr<std::ostream> stream_;
};

}} // namespace sk::logger

#endif // SK_OSTREAM_SINK_H
