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

    // Turns an executable's filename into a stable identifier: settings
    // stay attached to "stockfish17" even if the surrounding path moves.
    std::string sanitizeId(const std::string& filename) {
        std::string id;
        id.reserve(filename.size());
        for (char c : filename) {
            if (std::isalnum(static_cast<unsigned char>(c))) id += c;
            else id += '_';
        }
        return id.empty() ? std::string("engine") : id;
    }

    // Resolves the directory the running binary actually lives in, so
    // engines/ and buildin_engine/ are always found relative to the app
    // itself rather than the shell's current directory.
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
        // Fallback: resolve argv[0] itself (works for "./chess_tui" and
        // absolute invocations; a bare "chess_tui" found via $PATH is the
        // one case this can't recover, same as any other portable app).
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
    enginesFolder_ = dir + "/engines";
    builtinFolder_ = dir + "/buildin_engine/" + detectPlatformFolderName();
    ensureDirectory(dir + "/engines");
    defaultEngineId_ = loadDefaultEngineId();
    rescan();
}

void EngineManager::scanFolder(const std::string& folder, bool builtin) {
    DIR* dir = opendir(folder.c_str());
    if (!dir) return;
    struct dirent* entry;
    while ((entry = readdir(dir)) != nullptr) {
        std::string name = entry->d_name;
        if (name == "." || name == "..") continue;
        std::string fullPath = folder + "/" + name;
        if (!isExecutableFile(fullPath)) continue;

        EngineInfo info;
        info.id = sanitizeId(name);
        info.displayName = name; // replaced with the real "id name" once queried
        info.path = fullPath;
        info.builtin = builtin;

        // Keep a previously-queried option list around across rescans
        // instead of forgetting it (and forcing a relaunch) every time.
        if (EngineInfo* existing = find(info.id)) {
            if (existing->queried) {
                info.queried = true;
                info.options = existing->options;
                info.displayName = existing->displayName;
                info.author = existing->author;
            }
        }
        engines_.push_back(std::move(info));
    }
    closedir(dir);
}

void EngineManager::rescan() {
    engines_.clear();
    scanFolder(builtinFolder_, true);
    scanFolder(enginesFolder_, false);

    std::vector<std::string> present;
    present.reserve(engines_.size());
    for (const auto& e : engines_) present.push_back(e.id);
    pruneEngineOptions(present);

    if (!defaultEngineId_.empty() && !find(defaultEngineId_)) {
        // The saved default vanished (uninstalled/renamed) — fall back to
        // the built-in engine if one is present, otherwise clear it.
        defaultEngineId_.clear();
        for (const auto& e : engines_) if (e.builtin) { defaultEngineId_ = e.id; break; }
        saveDefaultEngineId(defaultEngineId_);
    } else if (defaultEngineId_.empty()) {
        for (const auto& e : engines_) if (e.builtin) { defaultEngineId_ = e.id; break; }
    }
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
        return false;
    }
    *target = probe.info(); // now carries the real name/author/options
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

} // namespace chess
