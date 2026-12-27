/**
 * @file SimpleSinkFactory.h
 * @brief Constructs SimpleLogger sinks from their configuration.
 *
 * Copyright (c) 2026 Stephen Kouretas. All Rights Reserved.
 *
 * @author Stephen Kouretas <stephen.kouretas@gmail.com>
 * @date Created: December 27, 2026
 */
#ifndef SK_SIMPLE_SINK_FACTORY_H
#define SK_SIMPLE_SINK_FACTORY_H

#include <Sink.h>
#include <SinkConfig.h>

#include <memory>

namespace sk { namespace logger {

/** @brief Builds configured SimpleLogger sinks from shared sink settings. */
class SimpleSinkFactory
{
public:
    /**
     * @brief Construct a configured sink for a supported configuration.
     * @param config Sink type, properties, pattern, filters, and level.
     * @return Configured sink.
     * @throws ParseException if the sink type is unsupported, required
     *         properties are missing or invalid, or a file sink cannot be
     *         opened.
     */
    static std::shared_ptr<Sink> create(const SinkConfig& config);
};

}} // namespace sk::logger

#endif // SK_SIMPLE_SINK_FACTORY_H
