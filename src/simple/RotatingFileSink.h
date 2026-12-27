/**
 * @file RotatingFileSink.h
 * @brief Size-based rotating file output for SimpleLogger.
 *
 * Copyright (c) 2026 Stephen Kouretas. All Rights Reserved.
 *
 * @author Stephen Kouretas <stephen.kouretas@gmail.com>
 * @date Created: December 27, 2026
 */
#ifndef SK_ROTATING_FILE_SINK_H
#define SK_ROTATING_FILE_SINK_H

#include <SinkBase.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace sk { namespace logger {

/** @brief Appends configured records to a file and rotates it by maximum size. */
class RotatingFileSink : public SinkBase
{
public:
    /**
     * @brief Create a rotating file sink and append to the active file.
     * @param path Active log file path.
     * @param maxSize Maximum active file size in bytes; must be positive.
     * @param maxFiles Number of numbered backup files to retain; must be positive.
     * @param pattern Canonical log pattern.
     * @param level Optional maximum accepted severity.
     * @param filters Filters that must all accept a record.
     * @throws std::invalid_argument if the path is empty or a limit is zero.
     * @throws std::filesystem::filesystem_error if the active file cannot be inspected.
     * @throws std::ios_base::failure if the active file cannot be opened.
     */
    RotatingFileSink(std::filesystem::path path, std::size_t maxSize,
                     std::size_t maxFiles, std::string pattern,
                     std::optional<Logger::Level> level = std::nullopt,
                     std::vector<std::shared_ptr<const Filter>> filters = {});

protected:
    void writeOutput(const LogRecord& record, std::string_view rendered) override;
    void flushOutput() override;

private:
    void rotate();
    void openFile();

    std::filesystem::path path_;
    std::size_t maxSize_;
    std::size_t maxFiles_;
    std::uintmax_t currentSize_ = 0;
    std::ofstream file_;
};

}} // namespace sk::logger

#endif // SK_ROTATING_FILE_SINK_H
