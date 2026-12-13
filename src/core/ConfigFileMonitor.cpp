/**
 * @file ConfigFileMonitor.cpp
 * @brief Polls a configuration file for content changes using an injectable clock.
 *
 * Copyright (c) 2026 Stephen Kouretas. All Rights Reserved.
 *
 * @author Stephen Kouretas <stephen.kouretas@gmail.com>
 * @date Created: December 12, 2026
 */
#include "ConfigFileMonitor.h"
#include "SteadyClock.h"

#include <exception>
#include <fstream>
#include <iostream>
#include <iterator>
#include <system_error>
#include <utility>

namespace sk { namespace logger {

namespace {

std::filesystem::path normalizeMonitoredPath(const std::filesystem::path& filePath)
{
    // Convert relative paths to absolute so subsequent directory changes do not break
    // monitoring, but do NOT canonicalize symlinks — Kubernetes ConfigMaps and symlinks
    // rely on re-resolving the original link path on every poll.
    std::error_code ec;
    std::filesystem::path absPath = std::filesystem::absolute(filePath, ec);
    return ec ? filePath : absPath;
}

bool readFileContent(const std::filesystem::path& path,
                     std::string& outContent,
                     std::string& outError)
{
    std::error_code ec;
    if (!std::filesystem::exists(path, ec))
    {
        outError = ec ? ec.message() : "file does not exist";
        return false;
    }

    std::ifstream file(path, std::ios::binary);
    if (!file.is_open())
    {
        outError = "cannot open file";
        return false;
    }

    std::string content((std::istreambuf_iterator<char>(file)),
                        std::istreambuf_iterator<char>());
    if (file.bad())
    {
        outError = "I/O error while reading file";
        return false;
    }

    outContent = std::move(content);
    return true;
}

} // namespace

ConfigFileMonitor::ConfigFileMonitor(const std::filesystem::path& filePath,
                                     std::chrono::seconds interval,
                                     std::string initialContent,
                                     OnChangeCallback onChange,
                                     OnErrorCallback onError,
                                     std::shared_ptr<IClock> clock)
    : m_filePath(normalizeMonitoredPath(filePath)),
      m_clock(clock ? std::move(clock) : std::make_shared<SteadyClock>()),
      m_onChange(std::move(onChange)),
      m_onError(std::move(onError)),
      m_lastAttemptedContent(std::move(initialContent)),
      m_intervalSeconds(static_cast<int>(interval.count() > 0 ? interval.count() : 0))
{
}

ConfigFileMonitor::~ConfigFileMonitor()
{
    stop();
}

void ConfigFileMonitor::start()
{
    std::lock_guard<std::mutex> lock(m_lifecycleMutex);
    if (m_intervalSeconds.load() <= 0 || m_running.load())
        return;

    if (m_thread.joinable())
    {
        if (std::this_thread::get_id() == m_thread.get_id())
            return;
        m_thread.join();
    }

    m_stopRequested.store(false);
    m_rescheduleRequested.store(false);
    m_running.store(true);
    m_thread = std::thread(&ConfigFileMonitor::runLoop, this);
}

void ConfigFileMonitor::stop()
{
    std::lock_guard<std::mutex> lock(m_lifecycleMutex);
    m_stopRequested.store(true);
    m_running.store(false);
    m_clock->wakeAll();

    if (m_thread.joinable() && std::this_thread::get_id() != m_thread.get_id())
        m_thread.join();

    {
        std::lock_guard<std::mutex> pollLock(m_pollMutex);
        m_pollCv.notify_all();
    }
}

void ConfigFileMonitor::updateInterval(std::chrono::seconds interval)
{
    const int seconds = interval.count() > 0
                            ? static_cast<int>(interval.count())
                            : 0;

    std::lock_guard<std::mutex> lock(m_lifecycleMutex);
    m_intervalSeconds.store(seconds);

    if (seconds <= 0)
    {
        m_stopRequested.store(true);
        m_running.store(false);
        m_clock->wakeAll();
        if (m_thread.joinable() && std::this_thread::get_id() != m_thread.get_id())
            m_thread.join();
        {
            std::lock_guard<std::mutex> pollLock(m_pollMutex);
            m_pollCv.notify_all();
        }
        return;
    }

    m_rescheduleRequested.store(true);
    m_clock->wakeAll();

    if (!m_running.load())
    {
        m_stopRequested.store(false);
        m_rescheduleRequested.store(false);
        m_running.store(true);
        m_thread = std::thread(&ConfigFileMonitor::runLoop, this);
    }
}

bool ConfigFileMonitor::isRunning() const
{
    return m_running.load();
}

std::chrono::seconds ConfigFileMonitor::getInterval() const
{
    return std::chrono::seconds(m_intervalSeconds.load());
}

std::size_t ConfigFileMonitor::pollCount() const
{
    std::lock_guard<std::mutex> lock(m_pollMutex);
    return m_pollCount;
}

void ConfigFileMonitor::waitForPollCount(std::size_t targetCount) const
{
    std::unique_lock<std::mutex> lock(m_pollMutex);
    m_pollCv.wait(lock, [this, targetCount]() {
        return m_pollCount >= targetCount || m_stopRequested.load();
    });
}

void ConfigFileMonitor::reportError(const std::string& message) const
{
    if (m_onError)
    {
        m_onError(message);
    }
    else
    {
        std::cerr << message << std::endl;
    }
}

void ConfigFileMonitor::pollOnce()
{
    std::lock_guard<std::mutex> operationLock(m_pollOperationMutex);

    std::string content;
    std::string readError;
    if (!readFileContent(m_filePath, content, readError))
    {
        if (readError != m_lastReadError)
        {
            m_lastReadError = readError;
            reportError("ConfigFileMonitor: unable to read '" + m_filePath.string() +
                        "': " + readError);
        }
    }
    else
    {
        m_lastReadError.clear();
        if (content != m_lastAttemptedContent)
        {
            // Record attempted content before applying so a persistently broken config
            // only reports an error once until the file is edited again.
            m_lastAttemptedContent = content;
            try
            {
                if (m_onChange)
                    m_onChange(content);
            }
            catch (const std::exception& ex)
            {
                reportError(std::string("ConfigFileMonitor: failed to apply updated config '") +
                            m_filePath.string() + "': " + ex.what());
            }
            catch (...)
            {
                reportError("ConfigFileMonitor: unknown error applying updated config '" +
                            m_filePath.string() + "'");
            }
        }
    }

    {
        std::lock_guard<std::mutex> lock(m_pollMutex);
        ++m_pollCount;
        m_pollCv.notify_all();
    }
}

void ConfigFileMonitor::runLoop()
{
    IClock::time_point lastCheck = m_clock->now();
    while (!m_stopRequested.load())
    {
        const int intervalSec = m_intervalSeconds.load();
        if (intervalSec <= 0)
            break;

        const IClock::time_point deadline = lastCheck + std::chrono::seconds(intervalSec);
        const bool wokenEarly = m_clock->waitUntil(deadline, [this]() {
            return m_stopRequested.load() || m_rescheduleRequested.load();
        });

        if (m_stopRequested.load())
            break;

        if (wokenEarly && m_rescheduleRequested.exchange(false))
        {
            const int updatedSec = m_intervalSeconds.load();
            if (updatedSec <= 0)
                break;
            lastCheck = m_clock->now();
            continue;
        }

        lastCheck = m_clock->now();
        pollOnce();
    }

    m_running.store(false);
}

}} // namespace sk::logger
