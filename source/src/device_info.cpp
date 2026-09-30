// device_info.cpp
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
#include "device_info.hpp"
#include "number_format.hpp"
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <set>
#include <thread>
#include <utility>
#include <unistd.h>

#if defined(__linux__)
#include <sched.h>
#endif

#if defined(__APPLE__)
#include <sys/sysctl.h>
#include <sys/types.h>
#endif

namespace chess {

namespace {

std::string toLowerCopy(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::string trimCopy(const std::string& s) {
    size_t begin = 0;
    size_t end = s.size();
    while (begin < end && std::isspace(static_cast<unsigned char>(s[begin]))) begin++;
    while (end > begin && std::isspace(static_cast<unsigned char>(s[end - 1]))) end--;
    return s.substr(begin, end - begin);
}

int countLogicalThreads() {
#if defined(__linux__)
    cpu_set_t set;
    CPU_ZERO(&set);
    if (sched_getaffinity(0, sizeof(set), &set) == 0) {
        int n = CPU_COUNT(&set);
        if (n > 0) return n;
    }
#endif
    long online = sysconf(_SC_NPROCESSORS_ONLN);
    if (online > 0) return static_cast<int>(online);
    unsigned hinted = std::thread::hardware_concurrency();
    return hinted > 0 ? static_cast<int>(hinted) : 1;
}

int countPhysicalCores() {
#if defined(__APPLE__)
    int value = 0;
    size_t size = sizeof(value);
    if (sysctlbyname("hw.physicalcpu", &value, &size, nullptr, 0) == 0 && value > 0) return value;
    return 0;
#elif defined(__linux__)
    std::ifstream in("/proc/cpuinfo");
    if (!in.is_open()) return 0;
    std::set<std::pair<std::string, std::string>> cores;
    std::string line, physicalId, coreId;
    bool haveCore = false;
    auto flush = [&]() {
        if (haveCore) cores.insert({physicalId, coreId});
        physicalId.clear();
        coreId.clear();
        haveCore = false;
    };
    while (std::getline(in, line)) {
        if (line.empty()) { flush(); continue; }
        auto colon = line.find(':');
        if (colon == std::string::npos) continue;
        std::string key = trimCopy(line.substr(0, colon));
        std::string value = trimCopy(line.substr(colon + 1));
        if (key == "physical id") physicalId = value;
        else if (key == "core id") { coreId = value; haveCore = true; }
    }
    flush();
    return static_cast<int>(cores.size());
#else
    return 0;
#endif
}

long long readTotalRamMb() {
#if defined(__APPLE__)
    uint64_t bytes = 0;
    size_t size = sizeof(bytes);
    if (sysctlbyname("hw.memsize", &bytes, &size, nullptr, 0) == 0 && bytes > 0) {
        return static_cast<long long>(bytes / (1024ULL * 1024ULL));
    }
#endif
#if defined(__linux__)
    std::ifstream in("/proc/meminfo");
    std::string label;
    long long kilobytes = 0;
    std::string unit;
    while (in >> label) {
        if (label == "MemTotal:") {
            if (in >> kilobytes) {
                in >> unit;
                if (kilobytes > 0) return kilobytes / 1024;
            }
            break;
        }
        in.ignore(4096, '\n');
    }
#endif
#if defined(_SC_PHYS_PAGES) && defined(_SC_PAGE_SIZE)
    long pages = sysconf(_SC_PHYS_PAGES);
    long pageSize = sysconf(_SC_PAGE_SIZE);
    if (pages > 0 && pageSize > 0) {
        return static_cast<long long>(pages) * static_cast<long long>(pageSize) / (1024LL * 1024LL);
    }
#endif
    return 0;
}

}

DeviceInfo detectDeviceInfo() {
    DeviceInfo info;
    info.logicalThreads = countLogicalThreads();
    info.physicalCores = std::min(countPhysicalCores(), info.logicalThreads);
    info.totalRamMb = readTotalRamMb();
    return info;
}

const DeviceInfo& deviceInfo() {
    static const DeviceInfo cached = detectDeviceInfo();
    return cached;
}

long long recommendedThreads(const DeviceInfo& info) {
    return info.logicalThreads > 0 ? info.logicalThreads : 0;
}

long long recommendedHashMb(const DeviceInfo& info) {
    if (info.totalRamMb <= 0) return 0;
    return std::max(1LL, info.totalRamMb * 3 / 4);
}

bool isThreadsOption(const std::string& optionName) {
    return toLowerCopy(optionName) == "threads";
}

bool isHashOption(const std::string& optionName) {
    return toLowerCopy(optionName) == "hash";
}

std::string deviceSummaryLine(const DeviceInfo& info) {
    std::string line = "Device: " + std::to_string(info.logicalThreads) + " threads";
    if (info.physicalCores > 0) line += " (" + std::to_string(info.physicalCores) + " cores)";
    if (info.totalRamMb > 0) line += ", " + withThousands(info.totalRamMb) + " MB RAM";
    return line;
}

}
