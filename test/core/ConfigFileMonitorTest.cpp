/**
 * @file ConfigFileMonitorTest.cpp
 * @brief Unit tests for ConfigFileMonitor using an injected FakeClock.
 *
 * Copyright (c) 2026 Stephen Kouretas. All Rights Reserved.
 *
 * @author Stephen Kouretas <stephen.kouretas@gmail.com>
 * @date Created: December 12, 2026
 */
#include <gtest/gtest.h>
#include <ConfigFileMonitor.h>
#include "FakeClock.h"

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

using namespace sk::logger;
using sk::logger::test::FakeClock;
namespace fs = std::filesystem;

namespace {

class ConfigFileMonitorTest : public ::testing::Test
{
protected:
    fs::path tempDir;

    void SetUp() override
    {
        static std::atomic<int> counter{0};
        const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();
        const std::string uniqueName =
            std::string("sk_logger_mon_test_") +
            (info ? info->name() : "unknown") + "_" +
            std::to_string(++counter);
        tempDir = fs::temp_directory_path() / uniqueName;
        fs::remove_all(tempDir);
        fs::create_directories(tempDir);
    }

    void TearDown() override
    {
        std::error_code ec;
        fs::remove_all(tempDir, ec);
    }

    static void writeFile(const fs::path& path, const std::string& content)
    {
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        ASSERT_TRUE(out.is_open()) << "Failed to open " << path;
        out.write(content.data(), static_cast<std::streamsize>(content.size()));
        out.close();
        ASSERT_TRUE(out.good());
    }

    static bool createFileSymlinkOrSkip(const fs::path& target, const fs::path& link)
    {
        std::error_code ec;
        fs::create_symlink(target, link, ec);
        if (ec)
        {
#ifdef _WIN32
            if (ec == std::errc::operation_not_permitted || ec.value() == 1314)
                return false;
#endif
            ADD_FAILURE() << "create_symlink failed: " << ec.message();
            return false;
        }
        return true;
    }

    static bool createDirSymlinkOrSkip(const fs::path& target, const fs::path& link)
    {
        std::error_code ec;
        fs::create_directory_symlink(target, link, ec);
        if (ec)
        {
#ifdef _WIN32
            if (ec == std::errc::operation_not_permitted || ec.value() == 1314)
                return false;
#endif
            ADD_FAILURE() << "create_directory_symlink failed: " << ec.message();
            return false;
        }
        return true;
    }

    static void swapDirectorySymlink(const fs::path& target, const fs::path& link)
    {
        const fs::path tmpLink = link.parent_path() / "..data_tmp";
        std::error_code ec;
        fs::remove(tmpLink, ec);
        fs::create_directory_symlink(target, tmpLink, ec);
        ASSERT_FALSE(ec) << "Failed to create tmp dir symlink: " << ec.message();

        fs::rename(tmpLink, link, ec);
        if (ec)
        {
            // On Windows, renaming over an existing directory symlink can fail;
            // replace explicitly so the test exercises ConfigMap symlink swaps cross-platform.
            std::error_code rmEc;
            fs::remove(link, rmEc);
            ASSERT_FALSE(rmEc) << "Failed to remove old dir symlink: " << rmEc.message();
            fs::rename(tmpLink, link, ec);
        }
        ASSERT_FALSE(ec) << "Failed to swap dir symlink: " << ec.message();
    }
};

} // namespace

TEST_F(ConfigFileMonitorTest, ZeroIntervalDoesNotStartThreadOrWait)
{
    const fs::path cfgPath = tempDir / "logger.json";
    writeFile(cfgPath, R"({"loggers":[]})");

    auto clock = std::make_shared<FakeClock>();
    int calls = 0;
    ConfigFileMonitor monitor(
        cfgPath, std::chrono::seconds(0), R"({"loggers":[]})",
        [&](const std::string&) { ++calls; }, nullptr, clock);

    monitor.start();
    EXPECT_FALSE(monitor.isRunning());
    EXPECT_EQ(clock->waiterCount(), 0u);
    EXPECT_EQ(monitor.pollCount(), 0u);
    EXPECT_EQ(calls, 0);
}

TEST_F(ConfigFileMonitorTest, PollsOnlyAfterConfiguredIntervalElapses)
{
    const fs::path cfgPath = tempDir / "logger.json";
    const std::string initial = R"({"monitor_interval":10,"loggers":[]})";
    const std::string updated = R"({"monitor_interval":10,"loggers":[{"name":"root","level":"DEBUG"}]})";
    writeFile(cfgPath, initial);

    auto clock = std::make_shared<FakeClock>();
    std::vector<std::string> observed;
    ConfigFileMonitor monitor(
        cfgPath, std::chrono::seconds(10), initial,
        [&](const std::string& content) { observed.push_back(content); }, nullptr, clock);

    monitor.start();
    ASSERT_TRUE(monitor.isRunning());

    clock->waitForWaiter();
    writeFile(cfgPath, updated);

    // Partial advance (4s + 5s = 9s < 10s) must not trigger a poll.
    clock->advance(std::chrono::seconds(4));
    clock->advance(std::chrono::seconds(5));
    EXPECT_EQ(monitor.pollCount(), 0u);
    EXPECT_TRUE(observed.empty());

    // Advancing the final 1s completes the 10s interval and detects the update.
    clock->advance(std::chrono::seconds(1));
    monitor.waitForPollCount(1);

    ASSERT_EQ(observed.size(), 1u);
    EXPECT_EQ(observed[0], updated);
    monitor.stop();
    EXPECT_FALSE(monitor.isRunning());
}

TEST_F(ConfigFileMonitorTest, UnchangedContentDoesNotInvokeCallback)
{
    const fs::path cfgPath = tempDir / "logger.json";
    const std::string initial = R"({"monitor_interval":5,"loggers":[]})";
    writeFile(cfgPath, initial);

    auto clock = std::make_shared<FakeClock>();
    int calls = 0;
    ConfigFileMonitor monitor(
        cfgPath, std::chrono::seconds(5), initial,
        [&](const std::string&) { ++calls; }, nullptr, clock);

    monitor.start();
    clock->waitForWaiter();
    clock->advance(std::chrono::seconds(5));
    monitor.waitForPollCount(1);
    EXPECT_EQ(calls, 0);

    clock->waitForWaiter();
    clock->advance(std::chrono::seconds(5));
    monitor.waitForPollCount(2);
    EXPECT_EQ(calls, 0);

    monitor.stop();
}

TEST_F(ConfigFileMonitorTest, DetectsSameLengthEditWithinSameFakeTimestamp)
{
    const fs::path cfgPath = tempDir / "logger.json";
    const std::string v1 = R"({"loggers":[{"name":"root","level":"INFO "}]})";
    const std::string v2 = R"({"loggers":[{"name":"root","level":"DEBUG"}]})";
    ASSERT_EQ(v1.size(), v2.size());
    writeFile(cfgPath, v1);

    auto clock = std::make_shared<FakeClock>();
    std::vector<std::string> observed;
    ConfigFileMonitor monitor(
        cfgPath, std::chrono::seconds(3), v1,
        [&](const std::string& content) { observed.push_back(content); }, nullptr, clock);

    monitor.start();
    clock->waitForWaiter();
    writeFile(cfgPath, v2);

    clock->advance(std::chrono::seconds(3));
    monitor.waitForPollCount(1);

    ASSERT_EQ(observed.size(), 1u);
    EXPECT_EQ(observed[0], v2);
    monitor.stop();
}

TEST_F(ConfigFileMonitorTest, DetectsTargetEditAndRetargetThroughFileSymlink)
{
    const fs::path targetA = tempDir / "target_a.json";
    const fs::path targetB = tempDir / "target_b.json";
    const fs::path linkPath = tempDir / "logger.json";

    const std::string v1 = R"({"loggers":[{"name":"root","level":"INFO"}]})";
    const std::string v2 = R"({"loggers":[{"name":"root","level":"WARN"}]})";
    const std::string v3 = R"({"loggers":[{"name":"root","level":"TRACE"}]})";

    writeFile(targetA, v1);
    writeFile(targetB, v3);
    if (!createFileSymlinkOrSkip(targetA, linkPath))
        GTEST_SKIP() << "Symlink creation requires elevated privileges on this host";

    auto clock = std::make_shared<FakeClock>();
    std::vector<std::string> observed;
    ConfigFileMonitor monitor(
        linkPath, std::chrono::seconds(5), v1,
        [&](const std::string& content) { observed.push_back(content); }, nullptr, clock);

    monitor.start();

    // 1. Edit targetA in place; monitor watching linkPath must detect it.
    clock->waitForWaiter();
    writeFile(targetA, v2);
    clock->advance(std::chrono::seconds(5));
    monitor.waitForPollCount(1);
    ASSERT_EQ(observed.size(), 1u);
    EXPECT_EQ(observed[0], v2);

    // 2. Retarget symlink to targetB; monitor must detect v3.
    clock->waitForWaiter();
    fs::remove(linkPath);
    ASSERT_TRUE(createFileSymlinkOrSkip(targetB, linkPath));
    clock->advance(std::chrono::seconds(5));
    monitor.waitForPollCount(2);
    ASSERT_EQ(observed.size(), 2u);
    EXPECT_EQ(observed[1], v3);

    monitor.stop();
}

TEST_F(ConfigFileMonitorTest, DetectsKubernetesHelmConfigMapDataSymlinkSwap)
{
    // Simulate Kubernetes ConfigMap volume mount layout:
    //   logger.json -> ..data/logger.json
    //   ..data      -> ..2026_12_12_13_00_00
    const fs::path tsDir1 = tempDir / "..2026_12_12_13_00_00";
    const fs::path tsDir2 = tempDir / "..2026_12_12_13_05_00";
    fs::create_directories(tsDir1);
    fs::create_directories(tsDir2);

    const std::string v1 = R"({"monitor_interval":5,"loggers":[{"name":"root","level":"INFO"}]})";
    const std::string v2 = R"({"monitor_interval":5,"loggers":[{"name":"root","level":"DEBUG"}]})";
    writeFile(tsDir1 / "logger.json", v1);
    writeFile(tsDir2 / "logger.json", v2);

    const fs::path dataLink = tempDir / "..data";
    const fs::path cfgLink  = tempDir / "logger.json";
    if (!createDirSymlinkOrSkip(tsDir1.filename(), dataLink))
        GTEST_SKIP() << "Symlink creation requires elevated privileges on this host";
    if (!createFileSymlinkOrSkip(fs::path("..data") / "logger.json", cfgLink))
        GTEST_SKIP() << "Symlink creation requires elevated privileges on this host";

    auto clock = std::make_shared<FakeClock>();
    std::vector<std::string> observed;
    ConfigFileMonitor monitor(
        cfgLink, std::chrono::seconds(5), v1,
        [&](const std::string& content) { observed.push_back(content); }, nullptr, clock);

    monitor.start();
    clock->waitForWaiter();

    // Perform atomic ConfigMap ..data swap to ..2026_12_12_13_05_00
    swapDirectorySymlink(tsDir2.filename(), dataLink);

    clock->advance(std::chrono::seconds(5));
    monitor.waitForPollCount(1);

    ASSERT_EQ(observed.size(), 1u);
    EXPECT_EQ(observed[0], v2);

    monitor.stop();
}

TEST_F(ConfigFileMonitorTest, CallbackExceptionAndMissingFilePreserveMonitorLoop)
{
    const fs::path cfgPath = tempDir / "logger.json";
    const std::string v1 = R"({"loggers":[{"name":"root","level":"INFO"}]})";
    const std::string vBad = R"({ invalid json)";
    const std::string v2 = R"({"loggers":[{"name":"root","level":"ERROR"}]})";
    writeFile(cfgPath, v1);

    auto clock = std::make_shared<FakeClock>();
    std::vector<std::string> errors;
    std::vector<std::string> applied;

    ConfigFileMonitor monitor(
        cfgPath, std::chrono::seconds(4), v1,
        [&](const std::string& content) {
            if (content == vBad)
                throw std::runtime_error("simulated parse error");
            applied.push_back(content);
        },
        [&](const std::string& err) { errors.push_back(err); },
        clock);

    monitor.start();

    // Tick 1: file temporarily missing -> error reported, monitor keeps running.
    clock->waitForWaiter();
    fs::remove(cfgPath);
    clock->advance(std::chrono::seconds(4));
    monitor.waitForPollCount(1);
    EXPECT_EQ(errors.size(), 1u);
    EXPECT_TRUE(applied.empty());

    // Tick 2: broken JSON -> callback throws, error reported once, monitor keeps running.
    clock->waitForWaiter();
    writeFile(cfgPath, vBad);
    clock->advance(std::chrono::seconds(4));
    monitor.waitForPollCount(2);
    EXPECT_EQ(errors.size(), 2u);
    EXPECT_TRUE(applied.empty());

    // Tick 3: broken JSON unchanged -> no duplicate error spam.
    clock->waitForWaiter();
    clock->advance(std::chrono::seconds(4));
    monitor.waitForPollCount(3);
    EXPECT_EQ(errors.size(), 2u);

    // Tick 4: fixed JSON -> applied cleanly.
    clock->waitForWaiter();
    writeFile(cfgPath, v2);
    clock->advance(std::chrono::seconds(4));
    monitor.waitForPollCount(4);
    ASSERT_EQ(applied.size(), 1u);
    EXPECT_EQ(applied[0], v2);

    monitor.stop();
}

TEST_F(ConfigFileMonitorTest, DynamicIntervalUpdateAndSelfStopFromCallback)
{
    const fs::path cfgPath = tempDir / "logger.json";
    const std::string v1 = "v1";
    const std::string v2 = "v2";
    const std::string v3 = "v3";
    writeFile(cfgPath, v1);

    auto clock = std::make_shared<FakeClock>();
    std::vector<std::string> observed;
    std::unique_ptr<ConfigFileMonitor> monitor;

    monitor = std::make_unique<ConfigFileMonitor>(
        cfgPath, std::chrono::seconds(10), v1,
        [&](const std::string& content) {
            observed.push_back(content);
            if (content == v2)
                monitor->updateInterval(std::chrono::seconds(2));
            else if (content == v3)
                monitor->updateInterval(std::chrono::seconds(0)); // self-stop from monitor thread
        },
        nullptr,
        clock);

    monitor->start();
    clock->waitForWaiter();

    // Update to v2 -> shrinks interval from 10s to 2s.
    writeFile(cfgPath, v2);
    clock->advance(std::chrono::seconds(10));
    monitor->waitForPollCount(1);
    ASSERT_EQ(observed.size(), 1u);
    EXPECT_EQ(monitor->getInterval(), std::chrono::seconds(2));

    // Wait for monitor to park on the new 2s deadline, then update to v3 -> self-stops.
    clock->waitForWaiter();
    writeFile(cfgPath, v3);
    clock->advance(std::chrono::seconds(2));
    monitor->waitForPollCount(2);

    ASSERT_EQ(observed.size(), 2u);
    EXPECT_EQ(observed[1], v3);
    EXPECT_FALSE(monitor->isRunning());
    monitor->stop();
}
