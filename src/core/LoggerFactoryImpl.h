/**
 * @file LoggerFactoryImpl.h
 * @brief Internal implementation for LoggerFactory.
 *
 * Copyright (c) 2025 Stephen Kouretas. All Rights Reserved.
 *
 * @author Stephen Kouretas <stephen.kouretas@gmail.com>
 * @date Created: November 16, 2025
 */
#ifndef SK_LOGGER_FACTORY_IMPL_H
#define SK_LOGGER_FACTORY_IMPL_H

#include <logger/Logger.h>
#include <ConfigFileMonitor.h>
#include <ILoggerBackend.h>
#include <LoggerConfig.h>
#include <ProxyBackend.h>
#include <LoggerHierarchy.h>
#include <SinkConfig.h>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace sk { namespace logger {

class LoggerFactoryImpl {
public:
    static LoggerFactoryImpl& getInstance();

    /**
     * @brief Set the active backend. Must be called once before getLogger().
     * @param backend Ownership transferred to the factory.
     */
    void setBackend(std::unique_ptr<ILoggerBackend> backend);

    LoggerPtr getLogger(const std::string& name);

    /**
     * @brief Atomically apply a parsed logger configuration under m_factoryLock.
     */
    void applyConfiguration(const std::vector<LoggerConfig>& configs);

    void configureConfigMonitor(const std::string& filePath,
                                std::optional<int> intervalSeconds,
                                std::string initialContent,
                                ConfigFileMonitor::OnChangeCallback onChange);

    void updateConfigMonitorInterval(std::optional<int> intervalSeconds);
    void stopConfigMonitor();
    bool isConfigMonitorRunning() const;
    std::size_t getConfigMonitorPollCount() const;
    void waitForConfigMonitorPollCount(std::size_t targetCount) const;

private:
    LoggerFactoryImpl();
    ~LoggerFactoryImpl();

    LoggerPtr getOrCreateLogger(const std::string& name);
    void configureLogger(LoggerPtr logger, const std::vector<SinkConfig>& sinks) const;
    void clearSinks(LoggerPtr logger) const;

    void clearAllLevels() const;
    void clearAllSinks() const;
    void clearAllFlushOn() const;
    void clearAllAdditivity() const;
    void propagateInheritedSinks(const std::set<std::string, std::less<>>& configured) const;

    /**
     * @brief Return a retained reference to the active config monitor.
     *
     * The shared_ptr is copied while m_monitorLock protects access to
     * m_configMonitor. The returned reference keeps the monitor alive while
     * callers inspect or stop it, even if it is disabled or replaced after this
     * method returns. Locking protects pointer access only; monitor operations
     * are intentionally performed after the lock is released.
     */
    std::shared_ptr<ConfigFileMonitor> getConfigMonitor() const;

    std::mutex                            m_factoryLock;
    LoggerHierarchy                       m_hierarchy;
    std::unique_ptr<ProxyBackend>         m_proxyBackend;

    mutable std::mutex                    m_monitorLock;
    std::shared_ptr<ConfigFileMonitor>    m_configMonitor;

};

}} // namespace sk::logger

#endif // SK_LOGGER_FACTORY_IMPL_H
