/**
 * @file RotatingFileSink.cpp
 * @brief Size-based rotating file output for SimpleLogger.
 *
 * Copyright (c) 2026 Stephen Kouretas. All Rights Reserved.
 *
 * @author Stephen Kouretas <stephen.kouretas@gmail.com>
 * @date Created: December 27, 2026
 */
#include "RotatingFileSink.h"

#include <limits>
#include <stdexcept>
#include <system_error>
#include <utility>

namespace {

bool pathExists(const std::filesystem::path& path)
{
    std::error_code error;
    const bool present = std::filesystem::exists(path, error);
    if (error)
        throw std::filesystem::filesystem_error(
            "RotatingFileSink: cannot inspect path", path, error);
    return present;
}

void removeFile(const std::filesystem::path& path)
{
    std::error_code error;
    std::filesystem::remove(path, error);
    if (error)
        throw std::filesystem::filesystem_error(
            "RotatingFileSink: cannot remove old backup", path, error);
}

void renameFile(const std::filesystem::path& from,
                const std::filesystem::path& to)
{
    std::error_code error;
    std::filesystem::rename(from, to, error);
    if (error)
        throw std::filesystem::filesystem_error(
            "RotatingFileSink: cannot rotate log file", from, to, error);
}

std::filesystem::path backupPath(const std::filesystem::path& path,
                                 std::size_t index)
{
    return std::filesystem::path(path.string() + "." + std::to_string(index));
}

} // namespace

namespace sk::logger {

RotatingFileSink::RotatingFileSink(std::filesystem::path path,
                                   std::size_t maxSize,
                                   std::size_t maxFiles,
                                   std::string pattern,
                                   std::optional<Logger::Level> level,
                                   std::vector<std::shared_ptr<const Filter>> filters)
    : SinkBase(std::move(pattern), level, std::move(filters)),
      path_(std::move(path)), maxSize_(maxSize), maxFiles_(maxFiles)
{
    if (path_.empty())
        throw std::invalid_argument("RotatingFileSink requires a path");
    if (maxSize_ == 0)
        throw std::invalid_argument("RotatingFileSink max_size must be positive");
    if (maxFiles_ == 0)
        throw std::invalid_argument("RotatingFileSink max_files must be positive");

    std::error_code error;
    if (std::filesystem::exists(path_, error))
    {
        currentSize_ = std::filesystem::file_size(path_, error);
        if (error)
            throw std::filesystem::filesystem_error(
                "RotatingFileSink: cannot determine current file size", path_, error);
    }
    else if (error)
    {
        throw std::filesystem::filesystem_error(
            "RotatingFileSink: cannot inspect current file", path_, error);
    }

    openFile();
}

void RotatingFileSink::writeOutput(const LogRecord&, std::string_view record)
{
    const auto recordSize = static_cast<std::uintmax_t>(record.size());
    const bool exceedsLimit = recordSize > maxSize_
        || currentSize_ > static_cast<std::uintmax_t>(maxSize_) - recordSize;

    if (currentSize_ != 0 && exceedsLimit)
        rotate();

    if (recordSize > static_cast<std::uintmax_t>(
                         std::numeric_limits<std::streamsize>::max()))
        throw std::length_error("RotatingFileSink: log record is too large to write");

    file_.write(record.data(), static_cast<std::streamsize>(record.size()));
    if (!file_)
        throw std::ios_base::failure("RotatingFileSink: failed to write log record");

    currentSize_ += recordSize;
}

void RotatingFileSink::flushOutput()
{
    file_.flush();
    if (!file_)
        throw std::ios_base::failure("RotatingFileSink: failed to flush log file");
}

void RotatingFileSink::rotate()
{
    file_.flush();
    if (!file_)
        throw std::ios_base::failure("RotatingFileSink: failed to flush before rotation");
    file_.close();
    if (file_.fail())
        throw std::ios_base::failure("RotatingFileSink: failed to close before rotation");

    removeFile(backupPath(path_, maxFiles_));
    for (std::size_t index = maxFiles_; index > 1; --index)
    {
        const auto from = backupPath(path_, index - 1);
        if (pathExists(from))
            renameFile(from, backupPath(path_, index));
    }
    if (pathExists(path_))
        renameFile(path_, backupPath(path_, 1));

    currentSize_ = 0;
    openFile();
}

void RotatingFileSink::openFile()
{
    file_.open(path_, std::ios::out | std::ios::app | std::ios::binary);
    if (!file_.is_open())
        throw std::ios_base::failure(
            "RotatingFileSink: cannot open file: " + path_.string());
}

} // namespace sk::logger
