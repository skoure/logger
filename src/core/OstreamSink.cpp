/**
 * @file OstreamSink.cpp
 * @brief Configured sink that writes records to an ostream.
 *
 * Copyright (c) 2026 Stephen Kouretas. All Rights Reserved.
 *
 * @author Stephen Kouretas <stephen.kouretas@gmail.com>
 * @date Created: December 27, 2026
 */
#include "OstreamSink.h"

#include <limits>
#include <stdexcept>
#include <utility>

namespace sk::logger {

OstreamSink::OstreamSink(std::shared_ptr<std::ostream> stream,
                         std::string pattern,
                         std::optional<Logger::Level> level,
                         std::vector<std::shared_ptr<const Filter>> filters)
    : SinkBase(std::move(pattern), level, std::move(filters)),
      stream_(std::move(stream))
{
    if (!stream_)
        throw std::invalid_argument("OstreamSink requires a stream");
}

void OstreamSink::writeOutput(const LogRecord&, std::string_view rendered)
{
    if (rendered.size() > static_cast<std::size_t>(
                              std::numeric_limits<std::streamsize>::max()))
        throw std::length_error("OstreamSink: log record is too large to write");

    stream_->write(rendered.data(),
                   static_cast<std::streamsize>(rendered.size()));
    if (!*stream_)
        throw std::ios_base::failure("OstreamSink: failed to write log record");
}

void OstreamSink::flushOutput()
{
    stream_->flush();
    if (!*stream_)
        throw std::ios_base::failure("OstreamSink: failed to flush output stream");
}

} // namespace sk::logger
