/**
 * @file LoggerFactoryImpl.cpp
 * @brief Singleton factory implementation for creating and retrieving logger instances.
 *
 * Copyright (c) 2025 Stephen Kouretas. All Rights Reserved.
 *
 * @author Stephen Kouretas <stephen.kouretas@gmail.com>
 * @date Created: November 08, 2025
 */
#include <LoggerFactoryImpl.h>
#include <GlobalOstreamSink.h>
#include <ProxyLogger.h>
#include <LoggerBase.h>
#include <logger/LoggerFactory.h>

using namespace sk::logger;

LoggerFactoryImpl& LoggerFactoryImpl::getInstance()
{
    static LoggerFactoryImpl factory;
    return factory;
}

LoggerFactoryImpl::LoggerFactoryImpl()
{
    m_proxyBackend = std::make_unique<ProxyBackend>();
}

LoggerFactoryImpl::~LoggerFactoryImpl()
{
    stopConfigMonitor();
    std::lock_guard<std::mutex> lock(m_factoryLock);
    m_hierarchy.clear();
}

void LoggerFactory::setLevelNames(const LevelNames& names)
{
    LoggerBase::setLevelNames(names);
}

void LoggerFactoryImpl::setBackend(std::unique_ptr<ILoggerBackend> backend)
{
    std::lock_guard<std::mutex> lock(m_factoryLock);

    // Materialise every proxy so all m_real pointers are non-null.
    // Use backend directly (before moving) so each proxy receives a real
    // backend logger
    for (const auto& [name, logger] : m_hierarchy.getAllLoggersTopDown()) {
        if (auto proxy = std::dynamic_pointer_cast<ProxyLogger>(logger)) {
            if (!proxy->getReal()) {
                auto real = backend->createLogger(name);
                proxy->setReal(real);
            }
        }
    }

    m_proxyBackend->setRealBackend(std::move(backend));
}

void LoggerFactoryImpl::configureLogger(LoggerPtr logger,
                                         const std::vector<SinkConfig>& sinks) const
{
    if (logger)
        m_proxyBackend->configureLogger(logger, sinks);
}

void LoggerFactory::addOstreamSink(
    std::ostream& os, const std::string& canonicalPattern,
    std::vector<std::shared_ptr<const Filter>> filters, Logger::Level level)
{
    addGlobalOstreamSink(os, canonicalPattern, std::move(filters), level);
}

void LoggerFactory::clearOstreamSinks()
{
    clearGlobalOstreamSinks();
}

// Returns the ancestor names of `name` that have no real logger assigned yet,
// ordered shallowest-first so each can be created before its children.
// Stops as soon as it finds an ancestor that already exists in the hierarchy.
static std::vector<std::string> missingAncestors(const std::string& name,
                                                  const LoggerHierarchy& h)
{
    std::vector<std::string> missing;
    std::string path = name;
    while (true) {
        size_t dot = path.find_last_of('.');
        if (dot == std::string::npos) {
            // Reached a top-level name — its parent is root.
            // Include root if it has no logger and we are not computing
            // ancestors for root itself.
            if (path != "root" && !h.getLogger("root"))
                missing.push_back("root");
            break;
        }
        path = path.substr(0, dot);
        if (h.getLogger(path)) break; // exists — its ancestors must too
        missing.push_back(path);
    }
    std::reverse(missing.begin(), missing.end());
    return missing;
}

LoggerPtr LoggerFactoryImpl::getLogger(const std::string& name)
{
    std::lock_guard<std::mutex> lock(m_factoryLock);
    return getOrCreateLogger(name);
}

LoggerPtr LoggerFactoryImpl::getOrCreateLogger(const std::string& name)
{

    LoggerPtr logger = m_hierarchy.getLogger(name);
    if (logger) return logger;

    // m_proxyBackend is always set (ProxyBackend from construction). During the SIOF
    // window ProxyBackend::createLogger returns a ProxyLogger; after the real
    // backend registers it returns a real logger. Both paths are identical here.
    for (const auto& ancestorName : missingAncestors(name, m_hierarchy)) {
        LoggerBasePtr pAncestor = m_proxyBackend->createLogger(ancestorName);
        m_hierarchy.addLogger(ancestorName, pAncestor);
        LoggerPtr parent = m_hierarchy.getParent(ancestorName);
        if (parent) {
            pAncestor->setParent(parent);
            m_proxyBackend->applyParentSinks(pAncestor, parent);
        }
    }

    LoggerBasePtr pLogger = m_proxyBackend->createLogger(name);
    m_hierarchy.addLogger(name, pLogger);

    LoggerPtr parentLogger = m_hierarchy.getParent(name);
    if (parentLogger) {
        pLogger->setParent(parentLogger);
        m_proxyBackend->applyParentSinks(pLogger, parentLogger);
    }
    return pLogger;
}


void LoggerFactoryImpl::clearSinks(LoggerPtr logger) const
{
    if (logger)
        m_proxyBackend->clearSinks(logger);
}

void LoggerFactoryImpl::clearAllLevels() const
{
    for (const auto& entry : m_hierarchy.getAllLoggersTopDown())
        entry.second->clearLevel();
}

void LoggerFactoryImpl::clearAllSinks() const
{
    for (const auto& entry : m_hierarchy.getAllLoggersTopDown())
        m_proxyBackend->clearSinks(entry.second);
}

void LoggerFactoryImpl::clearAllFlushOn() const
{
    for (const auto& entry : m_hierarchy.getAllLoggersTopDown())
        entry.second->clearFlushOn();
}

void LoggerFactoryImpl::clearAllAdditivity() const
{
    for (const auto& entry : m_hierarchy.getAllLoggersTopDown())
    {
        if (auto base = std::dynamic_pointer_cast<LoggerBase>(entry.second))
            base->setAdditivity(true);
    }
}

void LoggerFactoryImpl::applyConfiguration(const std::vector<LoggerConfig>& configs)
{
    std::lock_guard<std::mutex> lock(m_factoryLock);

    // Step 1: clean slate — clear all explicit levels, flush thresholds, additivity,
    // and sinks so that loggers not listed in this config revert to inherited behaviour.
    clearAllLevels();
    clearAllSinks();
    clearAllFlushOn();
    clearAllAdditivity();

    // Step 2: apply explicit levels and sinks from the config.
    std::set<std::string, std::less<>> configured;
    for (const LoggerConfig& lc : configs)
    {
        const std::string& name = lc.name;

        LoggerPtr logger = getOrCreateLogger(name);
        if (!logger)
            continue;

        if (lc.level.has_value())
            logger->setLevel(*lc.level);

        if (lc.flushOn.has_value())
            logger->setFlushOn(*lc.flushOn);

        if (auto base = std::dynamic_pointer_cast<LoggerBase>(logger))
            base->setAdditivity(lc.additivity);

        configureLogger(logger, lc.sinks);

        if (!lc.additivity && lc.sinks.empty())
            clearSinks(logger);

        configured.insert(name);
    }

    // Step 3: propagate parent sinks to all loggers not listed in the config,
    // walking in parent-before-child order so intermediate unconfigured loggers
    // receive correct sinks before their descendants inherit from them.
    propagateInheritedSinks(configured);
}

void LoggerFactoryImpl::configureConfigMonitor(const std::string& filePath,
                                               std::optional<int> intervalSeconds,
                                               std::string initialContent,
                                               ConfigFileMonitor::OnChangeCallback onChange)
{
    // Stop and join any previous monitor outside m_monitorLock first.
    stopConfigMonitor();

    if (!intervalSeconds.has_value() || *intervalSeconds <= 0)
        return; // Do not poll and do not create any polling threads when omitted or <= 0.

    auto monitor = std::make_shared<ConfigFileMonitor>(
        std::filesystem::path(filePath),
        std::chrono::seconds(*intervalSeconds),
        std::move(initialContent),
        std::move(onChange));

    {
        std::lock_guard<std::mutex> lock(m_monitorLock);
        m_configMonitor = monitor;
    }

    monitor->start();
}

std::shared_ptr<ConfigFileMonitor> LoggerFactoryImpl::getConfigMonitor() const
{
    // Copy under lock so the monitor remains alive and usable after this method
    // returns, even if m_configMonitor is later disabled or replaced.
    std::lock_guard<std::mutex> lock(m_monitorLock);
    return m_configMonitor;
}

void LoggerFactoryImpl::updateConfigMonitorInterval(std::optional<int> intervalSeconds)
{
    auto monitor = getConfigMonitor();
    if (!monitor)
        return;

    const int seconds = (intervalSeconds.has_value() && *intervalSeconds > 0)
                            ? *intervalSeconds
                            : 0;
    monitor->updateInterval(std::chrono::seconds(seconds));

    if (seconds <= 0)
    {
        std::lock_guard<std::mutex> lock(m_monitorLock);
        if (m_configMonitor == monitor)
            m_configMonitor.reset();
    }
}

void LoggerFactoryImpl::stopConfigMonitor()
{
    std::shared_ptr<ConfigFileMonitor> monitor;
    {
        std::lock_guard<std::mutex> lock(m_monitorLock);
        monitor = std::move(m_configMonitor);
    }

    if (monitor)
        monitor->stop();
}

bool LoggerFactoryImpl::isConfigMonitorRunning() const
{
    auto monitor = getConfigMonitor();
    return monitor && monitor->isRunning();
}

std::size_t LoggerFactoryImpl::getConfigMonitorPollCount() const
{
    auto monitor = getConfigMonitor();
    return monitor ? monitor->pollCount() : 0;
}

void LoggerFactoryImpl::waitForConfigMonitorPollCount(std::size_t targetCount) const
{
    auto monitor = getConfigMonitor();
    if (monitor)
        monitor->waitForPollCount(targetCount);
}

void LoggerFactoryImpl::propagateInheritedSinks(
    const std::set<std::string, std::less<>>& configured) const
{
    for (const auto& entry : m_hierarchy.getAllLoggersTopDown()) {
        LoggerPtr child = entry.second;
        
        // Check if this child logger was explicitly configured in the JSON
        bool isExplicitlyConfigured = configured.count(entry.first);

        // If it was explicitly configured, we ONLY want to apply parent sinks 
        // if additivity is enabled.
        if (isExplicitlyConfigured) {
            if (auto base = std::dynamic_pointer_cast<LoggerBase>(child)) {
                if (!base->getAdditivity()) {
                    continue; // Additivity is false; do not inherit parent sinks!
                }
            }
        }

        // Find the parent and apply sinks
        LoggerPtr parent = m_hierarchy.getParent(entry.first);
        if (parent) {
            m_proxyBackend->applyParentSinks(child, parent);
        }     
    }
}
