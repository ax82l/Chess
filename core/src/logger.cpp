// logger.cpp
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
#include "logger.hpp"
#include <algorithm>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <csignal>
#include <cstdlib>
#include <ctime>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace chess::log {

namespace {
    std::atomic<int> g_fd{-1};

    long long steadyMs() {
        return std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
    }

    std::string sanitize(const std::string& in) {
        std::string out;
        out.reserve(in.size());
        for (unsigned char c : in) {
            if (c == '\n' || c == '\r' || c == '\t') out += ' ';
            else if (c < 0x20 || c == 0x7F) out += '?';
            else out += static_cast<char>(c);
        }
        return out;
    }

    std::string clip(std::string text) {
        if (text.size() <= kMaxLineChars) return text;
        size_t cut = kMaxLineChars;
        while (cut > 0 && (static_cast<unsigned char>(text[cut]) & 0xC0) == 0x80) cut--;
        text.resize(cut);
        text += "...";
        return text;
    }

    std::string wallClockStamp() {
        auto now = std::chrono::system_clock::now();
        std::time_t secs = std::chrono::system_clock::to_time_t(now);
        long long ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() % 1000;
        std::tm tmv{};
        localtime_r(&secs, &tmv);
        char buf[48];
        std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d:%02d.%03d",
                      tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday, tmv.tm_hour, tmv.tm_min, tmv.tm_sec,
                      static_cast<int>(ms));
        return buf;
    }

    int openAppend(const std::string& path) {
        return open(path.c_str(), O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0600);
    }
}

const char* levelName(Level level) {
    switch (level) {
        case Level::Off:   return "off";
        case Level::Error: return "error";
        case Level::Warn:  return "warn";
        case Level::Info:  return "info";
        case Level::Debug: return "debug";
        case Level::Trace: return "trace";
    }
    return "off";
}

std::optional<Level> parseLevel(const std::string& text) {
    std::string t;
    for (char c : text) t += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (t == "off" || t == "none" || t == "0") return Level::Off;
    if (t == "error" || t == "1") return Level::Error;
    if (t == "warn" || t == "warning" || t == "2") return Level::Warn;
    if (t == "info" || t == "3") return Level::Info;
    if (t == "debug" || t == "4") return Level::Debug;
    if (t == "trace" || t == "5") return Level::Trace;
    return std::nullopt;
}

std::string defaultLogPath() {
    const char* home = std::getenv("HOME");
    if (!home || std::string(home).empty()) return "";
    return std::string(home) + "/.chess_by_ax82l_debug.log";
}

Logger& Logger::instance() {
    static Logger logger;
    return logger;
}

Logger::Logger() {
    startMs_ = steadyMs();
    const char* home = std::getenv("HOME");
    if (home) home_ = home;
    if (home_.size() <= 1) home_.clear();
}

Logger::~Logger() {
    closeFile();
}

void Logger::setLevel(Level level) {
    level_.store(level, std::memory_order_relaxed);
}

bool Logger::configure(Level level, const std::string& path, size_t maxBytes) {
    setLevel(level);
    if (level == Level::Off) {
        closeFile();
        return true;
    }
    if (fileOpen() || path.empty()) return true;
    return openFile(path, maxBytes);
}

void Logger::setPreferredPath(const std::string& path) {
    std::lock_guard<std::mutex> lock(mutex_);
    preferred_ = path;
}

std::string Logger::preferredPath() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return preferred_.empty() ? defaultLogPath() : preferred_;
}

bool Logger::openFile(const std::string& path, size_t maxBytes) {
    std::lock_guard<std::mutex> lock(mutex_);
    int old = g_fd.exchange(-1);
    if (old >= 0) close(old);
    path_.clear();
    fileBytes_ = 0;
    if (path.empty()) return false;
    int fd = openAppend(path);
    if (fd < 0) return false;
    struct stat st {};
    if (fstat(fd, &st) == 0 && st.st_size > 0) fileBytes_ = static_cast<size_t>(st.st_size);
    path_ = path;
    maxBytes_ = std::max<size_t>(maxBytes, 256);
    g_fd.store(fd);
    if (fileBytes_ >= maxBytes_) rotateLocked();
    return g_fd.load() >= 0;
}

void Logger::closeFile() {
    std::lock_guard<std::mutex> lock(mutex_);
    int old = g_fd.exchange(-1);
    if (old >= 0) close(old);
    path_.clear();
    fileBytes_ = 0;
}

bool Logger::fileOpen() const {
    return g_fd.load() >= 0;
}

std::string Logger::filePath() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return path_;
}

void Logger::rotateLocked() {
    int old = g_fd.exchange(-1);
    if (old >= 0) close(old);
    if (path_.empty()) return;
    std::string rotated = path_ + ".1";
    std::rename(path_.c_str(), rotated.c_str());
    int fd = openAppend(path_);
    fileBytes_ = 0;
    if (fd >= 0) g_fd.store(fd);
}

bool Logger::writeFileLocked(const std::string& line) {
    if (g_fd.load() < 0) return false;
    if (fileBytes_ > 0 && fileBytes_ + line.size() > maxBytes_) rotateLocked();
    int fd = g_fd.load();
    if (fd < 0) return false;
    const char* data = line.data();
    size_t left = line.size();
    while (left > 0) {
        ssize_t n = ::write(fd, data, left);
        if (n < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        data += n;
        left -= static_cast<size_t>(n);
    }
    fileBytes_ += line.size();
    return true;
}

std::string Logger::scrub(const std::string& text) const {
    if (home_.empty()) return text;
    std::string out;
    size_t pos = 0;
    for (;;) {
        size_t hit = text.find(home_, pos);
        if (hit == std::string::npos) { out.append(text, pos, std::string::npos); break; }
        out.append(text, pos, hit - pos);
        out += "~";
        pos = hit + home_.size();
    }
    return out;
}

void Logger::write(Level level, const std::string& tag, const std::string& text) {
    if (!enabled(level)) return;
    std::string clean = clip(sanitize(scrub(text)));
    std::string cleanTag = clip(sanitize(tag));
    std::string stamp = wallClockStamp();
    std::lock_guard<std::mutex> lock(mutex_);
    Entry entry;
    entry.seq = ++seq_;
    entry.uptimeMs = steadyMs() - startMs_;
    entry.level = level;
    entry.tag = cleanTag;
    entry.text = clean;
    ring_.push_back(entry);
    while (ring_.size() > kMemoryEntries) ring_.pop_front();

    if (g_fd.load() < 0) return;
    std::string upper = levelName(level);
    for (char& c : upper) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    while (upper.size() < 5) upper += ' ';
    std::string line = stamp + " " + upper + " [" + cleanTag + "] " + clean + "\n";
    if (!writeFileLocked(line)) dropped_++;
}

std::vector<Entry> Logger::recent(size_t count, const std::string& tag) const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<Entry> out;
    for (auto it = ring_.rbegin(); it != ring_.rend() && out.size() < count; ++it) {
        if (!tag.empty() && it->tag != tag) continue;
        out.push_back(*it);
    }
    std::reverse(out.begin(), out.end());
    return out;
}

uint64_t Logger::totalEntries() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return seq_;
}

uint64_t Logger::droppedWrites() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return dropped_;
}

void Logger::clearMemory() {
    std::lock_guard<std::mutex> lock(mutex_);
    ring_.clear();
}

void Logger::writeCrashNote(int signalNumber) {
    int fd = g_fd.load();
    if (fd < 0) return;
    char buf[64];
    size_t n = 0;
    bool fatal = signalNumber == SIGSEGV || signalNumber == SIGBUS || signalNumber == SIGFPE
                 || signalNumber == SIGILL || signalNumber == SIGABRT;
    const char* prefix = fatal ? "CRASH caught signal " : "STOPPED by signal ";
    size_t prefixLen = fatal ? sizeof("CRASH caught signal ") - 1 : sizeof("STOPPED by signal ") - 1;
    for (size_t i = 0; i < prefixLen && n < sizeof(buf) - 8; i++) buf[n++] = prefix[i];
    char digits[12];
    size_t d = 0;
    unsigned v = signalNumber < 0 ? 0u : static_cast<unsigned>(signalNumber);
    do { digits[d++] = static_cast<char>('0' + v % 10); v /= 10; } while (v > 0 && d < sizeof(digits));
    while (d > 0) buf[n++] = digits[--d];
    buf[n++] = '\n';
    ssize_t ignored = ::write(fd, buf, n);
    (void)ignored;
}

}
