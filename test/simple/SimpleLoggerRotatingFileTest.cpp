/**
 * @file SimpleLoggerRotatingFileTest.cpp
 * @brief Tests for the SimpleLogger rotating-file sink.
 *
 * Copyright (c) 2026 Stephen Kouretas. All Rights Reserved.
 *
 * @author Stephen Kouretas <stephen.kouretas@gmail.com>
 * @date Created: December 27, 2026
 */
#include <gtest/gtest.h>

#include <SimpleLoggerBackend.h>
#include <SimpleLogger.h>
#include <SimpleSinkFactory.h>
#include <logger/Exceptions.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

using namespace sk::logger;

namespace {

std::string readFile(const std::filesystem::path& path)
{
    std::ifstream file(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(file),
                       std::istreambuf_iterator<char>());
}

class SimpleLoggerRotatingFileTest : public ::testing::Test
{
protected:
    std::filesystem::path path;
    SimpleLoggerBackend backend;

    void SetUp() override
    {
        const auto ticks = std::chrono::steady_clock::now()
                               .time_since_epoch().count();
        path = std::filesystem::temp_directory_path()
               / ("simplelogger_rotation_" + std::to_string(ticks) + ".log");
    }

    void TearDown() override
    {
        for (std::size_t index = 0; index <= 3; ++index)
        {
            std::error_code error;
            std::filesystem::remove(
                index == 0 ? path : std::filesystem::path(
                    path.string() + "." + std::to_string(index)),
                error);
        }
    }

    LoggerPtr makeLogger(std::size_t maxSize, std::size_t maxFiles)
    {
        auto logger = backend.createLogger("SimpleLogger.RotatingFile");
        logger->setFlushOn(Logger::Level::Info);
        SinkConfig config;
        config.type = "rotating_file";
        config.pattern = "%m";
        config.properties["path"] = path.string();
        config.properties["max_size"] = std::to_string(maxSize);
        config.properties["max_files"] = std::to_string(maxFiles);
        backend.configureLogger(logger, {config});
        return logger;
    }
};

TEST_F(SimpleLoggerRotatingFileTest, RotatesBeforeWriteWouldExceedLimit)
{
    auto logger = makeLogger(8, 2);

    logger->info("AAAA");
    logger->info("BBBB");
    logger->info("CCCC");

    EXPECT_EQ(readFile(path), "CCCC");
    EXPECT_EQ(readFile(path.string() + ".1"), "AAAABBBB");
    EXPECT_FALSE(std::filesystem::exists(path.string() + ".2"));
}

TEST_F(SimpleLoggerRotatingFileTest, RetainsOnlyConfiguredNumberOfBackups)
{
    auto logger = makeLogger(4, 2);

    logger->info("1111");
    logger->info("2222");
    logger->info("3333");
    logger->info("4444");

    EXPECT_EQ(readFile(path), "4444");
    EXPECT_EQ(readFile(path.string() + ".1"), "3333");
    EXPECT_EQ(readFile(path.string() + ".2"), "2222");
    EXPECT_FALSE(std::filesystem::exists(path.string() + ".3"));
}

TEST_F(SimpleLoggerRotatingFileTest, KeepsOversizedRecordWhole)
{
    auto logger = makeLogger(5, 2);

    logger->info("1234");
    logger->info("123456");

    EXPECT_EQ(readFile(path), "123456");
    EXPECT_EQ(readFile(path.string() + ".1"), "1234");
}

TEST(SimpleSinkFactoryTest, RejectsUnsupportedSinkType)
{
    SinkConfig config;
    config.type = "unsupported";

    EXPECT_THROW(SimpleSinkFactory::create(config), ParseException);
}

} // namespace
