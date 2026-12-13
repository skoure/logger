/**
 * @file ConfigFileMonitor.h
 * @brief Polls a configuration file for content changes using an injectable clock.
 *
 * Copyright (c) 2026 Stephen Kouretas. All Rights Reserved.
 *
 * @author Stephen Kouretas <stephen.kouretas@gmail.com>
 * @date Created: December 12, 2026
 */
#ifndef SK_LOGGER_CONFIG_FILE_MONITOR_H
#define SK_LOGGER_CONFIG_FILE_MONITOR_H

#include <IClock.h>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace sk { namespace logger {

/**
 * @class ConfigFileMonitor
 * @brief Watches a configuration file on a background thread at a fixed interval.
 *
 * Reads through symlinks and multi-hop symlink chains (such as Kubernetes/Helm
 * ConfigMap `..data` atomic directory swaps) on every scan interval and invokes
 * the change callback whenever the file content changes.
 *
 * When interval <= 0s, start() does not spawn any background thread.
 * This header is internal (not part of the public API).
 */
class ConfigFileMonitor
{
public:
    using OnChangeCallback = std::function<void(const std::string& content)>;
    using OnErrorCallback  = std::function<void(const std::string& message)>;

    /**
     * @brief Construct a monitor for @p filePath.
     *
     * @param filePath       Path to monitor (kept unresolved so symlink swaps are followed).
     * @param interval       Scan interval in seconds (<= 0 disables thread startup).
     * @param initialContent Initial file content already applied; prevents redundant initial reload.
     * @param onChange       Callback invoked on the monitor thread when content changes.
     * @param onError        Optional error handler (defaults to std::cerr if null).
     * @param clock          Clock implementation (defaults to SteadyClock if null).
     */
    ConfigFileMonitor(const std::filesystem::path& filePath,
                      std::chrono::seconds interval,
                      std::string initialContent,
                      OnChangeCallback onChange,
                      OnErrorCallback onError = nullptr,
                      std::shared_ptr<IClock> clock = nullptr);

    ~ConfigFileMonitor();

    ConfigFileMonitor(const ConfigFileMonitor&)            = delete;
    ConfigFileMonitor& operator=(const ConfigFileMonitor&) = delete;

    /** @brief Start the background polling thread if interval > 0s. */
    void start();

    /** @brief Stop the background polling thread and join if called from another thread. */
    void stop();

    /** @brief Update the polling interval; stops monitoring if @p interval <= 0s. */
    void updateInterval(std::chrono::seconds interval);

    /** @brief Perform a single synchronous poll check (useful for testing). */
    void pollOnce();

    /** @brief Return true if the monitor loop is currently active. */
    bool isRunning() const;

    /** @brief Return the monitored file path. */
    const std::filesystem::path& getFilePath() const { return m_filePath; }

    /** @brief Return the configured interval in seconds. */
    std::chrono::seconds getInterval() const;

    /** @brief Return the number of completed poll cycles. */
    std::size_t pollCount() const;

    /** @brief Block until pollCount() reaches at least @p targetCount (or stop requested). */
    void waitForPollCount(std::size_t targetCount) const;

private:
    void runLoop();
    void reportError(const std::string& message) const;

    const std::filesystem::path m_filePath;
    std::shared_ptr<IClock>     m_clock;
    OnChangeCallback            m_onChange;
    OnErrorCallback             m_onError;

    std::string                 m_lastAttemptedContent;
    std::string                 m_lastReadError;

    std::atomic<int>            m_intervalSeconds{0};
    std::atomic<bool>           m_running{false};
    std::atomic<bool>           m_stopRequested{false};
    std::atomic<bool>           m_rescheduleRequested{false};

    mutable std::mutex          m_lifecycleMutex;
    std::thread                  m_thread;

    mutable std::mutex              m_pollOperationMutex;
    mutable std::mutex              m_pollMutex;
    mutable std::condition_variable m_pollCv;
    std::size_t                     m_pollCount{0};
};

}} // namespace sk::logger

#endif // SK_LOGGER_CONFIG_FILE_MONITOR_H
