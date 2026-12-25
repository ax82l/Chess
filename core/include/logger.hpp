// logger.hpp
/*

* Chess — Terminal Chess Platform
* Copyright (C) 2026 ax82l
* 
* This program is free software: you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation, either version 3 of the License, or
* (at your option) any later version.
* 
* This program is distributed in the hope that it will be useful,
* but WITHOUT ANY WARRANTY; without even the implied warranty of
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
* GNU General Public License for more details.
* 
* You should have received a copy of the GNU General Public License
* along with this program. If not, see <https://www.gnu.org/licenses/>.
  */
#pragma once
#include <atomic>
#include <cstdint>
#include <deque>
#include <mutex>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace chess::log {

enum class Level { Off = 0, Error = 1, Warn = 2, Info = 3, Debug = 4, Trace = 5 };

const char* levelName(Level level);
std::optional<Level> parseLevel(const std::string& text);

struct Entry {
    uint64_t seq = 0;
    long long uptimeMs = 0;
    Level level = Level::Info;
    std::string tag;
    std::string text;
};

constexpr size_t kMemoryEntries = 200;
constexpr size_t kMaxLineChars = 1000;
constexpr size_t kDefaultMaxFileBytes = 1024 * 1024;

std::string defaultLogPath();

class Logger {
public:
    static Logger& instance();

    Level level() const { return level_.load(std::memory_order_relaxed); }
    bool enabled(Level l) const {
        Level cur = level();
        return cur != Level::Off && static_cast<int>(l) <= static_cast<int>(cur);
    }

    void setLevel(Level level);

    // Sets the level and keeps the file in step with it: Off closes the file,
    // anything else opens `path` when no file is open yet. Returns false only
    // if a file was needed and could not be opened (the memory ring still works).
    bool configure(Level level, const std::string& path, size_t maxBytes = kDefaultMaxFileBytes);

    // Where configure() callers should write: the path chosen with --log-file,
    // or the default one when nothing was chosen.
    void setPreferredPath(const std::string& path);
    std::string preferredPath() const;

    bool openFile(const std::string& path, size_t maxBytes = kDefaultMaxFileBytes);
    void closeFile();
    bool fileOpen() const;
    std::string filePath() const;

    void write(Level level, const std::string& tag, const std::string& text);

    std::vector<Entry> recent(size_t count, const std::string& tag = "") const;
    uint64_t totalEntries() const;
    uint64_t droppedWrites() const;
    void clearMemory();

    void writeCrashNote(int signalNumber);

    std::string scrub(const std::string& text) const;

private:
    Logger();
    ~Logger();
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    void rotateLocked();
    bool writeFileLocked(const std::string& line);

    std::atomic<Level> level_{Level::Off};
    mutable std::mutex mutex_;
    std::deque<Entry> ring_;
    uint64_t seq_ = 0;
    uint64_t dropped_ = 0;
    std::string path_;
    std::string preferred_;
    size_t maxBytes_ = kDefaultMaxFileBytes;
    size_t fileBytes_ = 0;
    std::string home_;
    long long startMs_ = 0;
};

}

#define CHESS_LOG(lvl, tag, expr) \
    do { \
        if (::chess::log::Logger::instance().enabled(lvl)) { \
            std::ostringstream chessLogStream_; \
            chessLogStream_ << expr; \
            ::chess::log::Logger::instance().write(lvl, tag, chessLogStream_.str()); \
        } \
    } while (0)

#define LOG_ERROR(tag, expr) CHESS_LOG(::chess::log::Level::Error, tag, expr)
#define LOG_WARN(tag, expr)  CHESS_LOG(::chess::log::Level::Warn, tag, expr)
#define LOG_INFO(tag, expr)  CHESS_LOG(::chess::log::Level::Info, tag, expr)
#define LOG_DEBUG(tag, expr) CHESS_LOG(::chess::log::Level::Debug, tag, expr)
#define LOG_TRACE(tag, expr) CHESS_LOG(::chess::log::Level::Trace, tag, expr)
