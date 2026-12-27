/**
 * @file SimpleSinkFactory.cpp
 * @brief Constructs SimpleLogger sinks from their configuration.
 *
 * Copyright (c) 2026 Stephen Kouretas. All Rights Reserved.
 *
 * @author Stephen Kouretas <stephen.kouretas@gmail.com>
 * @date Created: December 27, 2026
 */
#include "SimpleSinkFactory.h"

#include <RotatingFileSink.h>
#include <ConsoleSink.h>
#include <OstreamSink.h>
#include <logger/Exceptions.h>

#include <charconv>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>

namespace {

constexpr std::size_t kDefaultMaxSize = 10 * 1024 * 1024;
constexpr std::size_t kDefaultMaxFiles = 3;

std::size_t positiveSizeProperty(const sk::logger::SinkConfig& config,
                                 const char* key,
                                 std::size_t defaultValue)
{
    const auto it = config.properties.find(key);
    if (it == config.properties.end())
        return defaultValue;

    std::size_t value = 0;
    const char* begin = it->second.data();
    const char* end = begin + it->second.size();
    const auto result = std::from_chars(begin, end, value);
    if (result.ec != std::errc{} || result.ptr != end || value == 0)
        throw sk::logger::ParseException(
            std::string("SimpleSinkFactory::create: '")
            + key + "' must be a positive integer");
    return value;
}

std::shared_ptr<sk::logger::Sink> makeSink(
    const sk::logger::SinkConfig& config)
{
    using namespace sk::logger;

    if (config.type == "console")
    {
        const auto colorIt = config.properties.find("color");
        const bool color = colorIt != config.properties.end()
                           && colorIt->second == "true";
        auto stream = std::shared_ptr<std::ostream>(
            &std::clog, [](std::ostream*) { /* The static stream is not owned. */ });
        return std::make_shared<ConsoleSink>(
            std::move(stream), config.pattern, config.level, config.filters, color);
    }

    if (config.type == "file")
    {
        const auto pathIt = config.properties.find("path");
        if (pathIt == config.properties.end())
            throw ParseException(
                "SimpleSinkFactory::create: 'file' sink missing 'path'");

        auto stream = std::make_shared<std::ofstream>(
            pathIt->second, std::ios::out | std::ios::app);
        if (!stream->is_open())
            throw ParseException(
                "SimpleSinkFactory::create: cannot open file: "
                + pathIt->second);
        return std::make_shared<OstreamSink>(
            std::move(stream), config.pattern, config.level, config.filters);
    }

    if (config.type == "rotating_file")
    {
        const auto pathIt = config.properties.find("path");
        if (pathIt == config.properties.end())
            throw ParseException(
                "SimpleSinkFactory::create: 'rotating_file' sink missing 'path'");

        const auto maxSize = positiveSizeProperty(
            config, "max_size", kDefaultMaxSize);
        const auto maxFiles = positiveSizeProperty(
            config, "max_files", kDefaultMaxFiles);
        return std::make_shared<RotatingFileSink>(
            pathIt->second, maxSize, maxFiles, config.pattern,
            config.level, config.filters);
    }

    throw ParseException(
        "SimpleSinkFactory::create: unsupported sink type '"
        + config.type + "'");
}

} // namespace

namespace sk::logger {

std::shared_ptr<Sink> SimpleSinkFactory::create(const SinkConfig& config)
{
    return makeSink(config);
}

} // namespace sk::logger
