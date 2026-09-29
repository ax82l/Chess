// engine_manager.cpp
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
#include "engine_manager.hpp"
#include "uci_engine.hpp"
#include "settings_persistence.hpp"
#include <algorithm>
#include <set>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <unistd.h>
#include <climits>
#include <cstdlib>
#include <cctype>

#if defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

namespace chess {

namespace {
    bool isExecutableFile(const std::string& path) {
        struct stat st;
        if (stat(path.c_str(), &st) != 0) return false;
        if (!S_ISREG(st.st_mode)) return false;
        return (st.st_mode & S_IXUSR) != 0;
    }

    bool pathExists(const std::string& path) {
        struct stat st;
        return stat(path.c_str(), &st) == 0;
    }

    void ensureDirectory(const std::string& path) {
        if (!pathExists(path)) mkdir(path.c_str(), 0755);
    }

    std::string sanitizeId(const std::string& filename) {
        std::string id;
        id.reserve(filename.size());
        for (char c : filename) {
            if (std::isalnum(static_cast<unsigned char>(c))) id += c;
            else id += '_';
        }
        return id.empty() ? std::string("engine") : id;
    }

    std::string executableDirectory(const std::string& argv0) {
        char buf[PATH_MAX];
#if defined(__linux__)
        ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
        if (n > 0) {
            buf[n] = '\0';
            std::string full(buf);
            auto slash = full.find_last_of('/');
            if (slash != std::string::npos) return full.substr(0, slash);
        }
#elif defined(__APPLE__)
        uint32_t size = sizeof(buf);
        if (_NSGetExecutablePath(buf, &size) == 0) {
            char resolved[PATH_MAX];
            if (realpath(buf, resolved)) {
                std::string full(resolved);
                auto slash = full.find_last_of('/');
                if (slash != std::string::npos) return full.substr(0, slash);
            }
        }
#endif

        char resolved[PATH_MAX];
        if (realpath(argv0.c_str(), resolved)) {
            std::string full(resolved);
            auto slash = full.find_last_of('/');
            if (slash != std::string::npos) return full.substr(0, slash);
        }
        return ".";
    }
}

std::string EngineManager::detectPlatformFolderName() {
    struct utsname u;
    std::string machine = (uname(&u) == 0) ? std::string(u.machine) : "";
    auto isArm64 = [&] { return machine == "arm64" || machine == "aarch64"; };
    auto isArmv7 = [&] { return machine.rfind("armv7", 0) == 0 || machine == "arm"; };
    auto isRiscv64 = [&] { return machine == "riscv64"; };
    auto isX86_64 = [&] { return machine == "x86_64" || machine == "amd64"; };

#if defined(__ANDROID__)
    if (isArm64()) return "android_arm64";
    if (isArmv7()) return "android_armv7";
    return "android_arm64";
#elif defined(__APPLE__)
    (void)isRiscv64; (void)isX86_64;
    return "macos";
#elif defined(_WIN32)
    if (isArm64()) return "windows_arm64";
    return "windows_x86_64";
#elif defined(__linux__)
    if (isArm64()) return "linux_arm64";
    if (isArmv7()) return "linux_armv7";
    if (isRiscv64()) return "linux_riscv64";
    return "linux_x86_64";
#else
    return "unknown";
#endif
}

void EngineManager::init(const std::string& executableArgv0) {
    std::string dir = executableDirectory(executableArgv0);
    exeDir_ = dir;
    enginesFolder_ = dir + "/engines";
    ensureDirectory(enginesFolder_);

    std::string root = dir + "/buildin_engine";
    for (const char* rel : {"/buildin_engine", "/../buildin_engine", "/../../buildin_engine"}) {
        if (pathExists(dir + rel)) { root = dir + rel; break; }
    }
    ensureDirectory(root);
    for (const char* platform : {"android_arm64", "android_armv7", "linux_arm64", "linux_armv7",
                                 "linux_riscv64", "linux_x86_64", "macos", "windows_arm64", "windows_x86_64"}) {
        ensureDirectory(root + "/" + platform);
    }
    builtinFolder_ = root + "/" + detectPlatformFolderName();
    defaultEngineId_ = loadDefaultEngineId();
    rescan();
    queryAll();
}

bool looksLikeUnmarkedBinary(const std::string& name, const std::string& path) {
    auto dot = name.find_last_of('.');
    if (dot != std::string::npos) {
        std::string ext = name.substr(dot);
        for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (ext != ".exe") return false;
    }
    struct stat st;
    if (stat(path.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) return false;
    return st.st_size > 1024 * 1024;
}

bool isSkippedFolder(const std::string& name) {
    return name == "src" || name == "scripts" || name == "wiki" || name == "tests" || name[0] == '.';
}

void EngineManager::scanFolder(const std::string& folder, bool builtin, int depth) {
    DIR* dir = opendir(folder.c_str());
    if (!dir) return;
    std::vector<std::string> names;
    struct dirent* entry;
    while ((entry = readdir(dir)) != nullptr) {
        std::string name = entry->d_name;
        if (name == "." || name == "..") continue;
        names.push_back(name);
    }
    closedir(dir);
    std::sort(names.begin(), names.end());

    for (const std::string& name : names) {
        std::string fullPath = folder + "/" + name;
        struct stat st;
        if (stat(fullPath.c_str(), &st) != 0) continue;

        if (S_ISDIR(st.st_mode)) {
            if (depth < 2 && !isSkippedFolder(name)) scanFolder(fullPath, builtin, depth + 1);
            continue;
        }

        if (!isExecutableFile(fullPath)) {
            if (builtin && looksLikeUnmarkedBinary(name, fullPath)) chmod(fullPath.c_str(), 0755);
            if (!isExecutableFile(fullPath)) continue;
        }

        EngineInfo info;
        info.id = sanitizeId(name);
        info.displayName = name;
        info.path = fullPath;
        info.builtin = builtin;
        engines_.push_back(std::move(info));
    }
}

void EngineManager::rescan() {
    std::vector<EngineInfo> previous = std::move(engines_);
    engines_.clear();
    scanFolder(builtinFolder_, true);
    scanFolder(enginesFolder_, false);
    for (auto& e : engines_) {
        for (const auto& old : previous) {
            if (old.id == e.id && old.queryFailed) e.queryFailed = true;
            if (old.id == e.id && old.queried) {
                e.queried = true;
                e.options = old.options;
                e.displayName = old.displayName;
                e.author = old.author;
                break;
            }
        }
    }

    std::vector<std::string> present;
    present.reserve(engines_.size());
    for (const auto& e : engines_) present.push_back(e.id);
    pruneEngineOptions(present);

    if (!defaultEngineId_.empty() && !find(defaultEngineId_)) {

        defaultEngineId_.clear();
        for (const auto& e : engines_) if (e.builtin) { defaultEngineId_ = e.id; break; }
        saveDefaultEngineId(defaultEngineId_);
    } else if (defaultEngineId_.empty()) {
        for (const auto& e : engines_) if (e.builtin) { defaultEngineId_ = e.id; break; }
    }
    queryAll();
}

void EngineManager::queryAll() {
    for (auto& e : engines_) {
        if (e.queried || e.queryFailed) continue;
        std::string error;
        queryOptions(e.id, error);
    }
}

EngineGameSettings EngineManager::gameSettings(const std::string& id) const {
    auto it = gameSettingsCache_.find(id);
    if (it != gameSettingsCache_.end()) return it->second;
    EngineGameSettings loaded = loadEngineGameSettings(id);
    gameSettingsCache_[id] = loaded;
    return loaded;
}

void EngineManager::setGameSettings(const std::string& id, const EngineGameSettings& settings) {
    gameSettingsCache_[id] = settings;
    saveEngineGameSettings(id, settings);
}

EngineInfo* EngineManager::find(const std::string& id) {
    for (auto& e : engines_) if (e.id == id) return &e;
    return nullptr;
}

const EngineInfo* EngineManager::find(const std::string& id) const {
    for (const auto& e : engines_) if (e.id == id) return &e;
    return nullptr;
}

bool EngineManager::queryOptions(const std::string& id, std::string& error) {
    EngineInfo* target = find(id);
    if (!target) { error = "Unknown engine."; return false; }
    if (target->queried) return true;

    UciEngine probe(*target);
    if (!probe.connect()) {
        error = probe.lastError();
        target->queryFailed = true;
        return false;
    }
    *target = probe.info();
    probe.quit();
    return true;
}

std::map<std::string, std::string> EngineManager::optionValuesFor(const std::string& id) const {
    return loadEngineOptionValues(id);
}

void EngineManager::setOptionValue(const std::string& id, const std::string& optionName, const std::string& value) {
    saveEngineOptionValue(id, optionName, value);
}

void EngineManager::setDefaultEngineId(const std::string& id) {
    defaultEngineId_ = id;
    saveDefaultEngineId(id);
}

}
