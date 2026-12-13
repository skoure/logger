/**
 * @file LoggerConfigurator.cpp
 * @brief Drives the full configuration pipeline: JSON → LoggerConfig → backend.
 *
 * Copyright (c) 2026 Stephen Kouretas. All Rights Reserved.
 *
 * @author Stephen Kouretas <stephen.kouretas@gmail.com>
 * @date Created: March 28, 2026
 */
#include "LoggerConfigurator.h"
#include "JsonConfigParser.h"
#include "LoggerFactoryImpl.h"

#include <logger/Exceptions.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>

using namespace sk::logger;

// ---------------------------------------------------------------------------
// LoggerConfigurator::configureFromJsonString
// ---------------------------------------------------------------------------

void LoggerConfigurator::configureFromJsonString(const std::string& json)
{
    std::istringstream iss(json);
    Config parsed = JsonConfigParser::parse(iss);

    LoggerFactoryImpl& impl = LoggerFactoryImpl::getInstance();
    impl.stopConfigMonitor();
    impl.applyConfiguration(parsed.loggers);
}

// ---------------------------------------------------------------------------
// LoggerConfigurator::reloadFromJsonString — invoked by ConfigFileMonitor
// ---------------------------------------------------------------------------

void LoggerConfigurator::reloadFromJsonString(const std::string& json)
{
    std::istringstream iss(json);
    Config parsed = JsonConfigParser::parse(iss);

    LoggerFactoryImpl& impl = LoggerFactoryImpl::getInstance();
    impl.applyConfiguration(parsed.loggers);
    impl.updateConfigMonitorInterval(parsed.monitorIntervalSeconds);
}

// ---------------------------------------------------------------------------
// LoggerConfigurator::configureFromJsonFile
// ---------------------------------------------------------------------------

void LoggerConfigurator::configureFromJsonFile(const std::string& filePath)
{
    std::ifstream file(std::filesystem::path(filePath), std::ios::binary);
    if (!file.is_open())
        throw ParseException(
            "LoggerConfigurator: cannot open '" + filePath + "'");

    std::string content((std::istreambuf_iterator<char>(file)),
                        std::istreambuf_iterator<char>());
    if (file.bad())
        throw ParseException(
            "LoggerConfigurator: I/O error reading '" + filePath + "'");

    std::istringstream iss(content);
    Config parsed = JsonConfigParser::parse(iss);

    LoggerFactoryImpl& impl = LoggerFactoryImpl::getInstance();
    impl.applyConfiguration(parsed.loggers);
    impl.configureConfigMonitor(
        filePath,
        parsed.monitorIntervalSeconds,
        std::move(content),
        [](const std::string& updatedContent) {
            reloadFromJsonString(updatedContent);
        });
}
