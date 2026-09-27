// engine_manager.hpp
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
// Owns everything about "which engines exist": scanning the user's
// engines/ folder and the platform-matched buildin_engine/ subfolder,
// querying an engine's UCI options on demand, and persisting per-engine
// option values (auto-saved, and pruned once an engine disappears) so
// switching engines and coming back restores exactly what was set.
#pragma once
#include "engine_types.hpp"
#include <map>
#include <string>
#include <vector>

namespace chess {

class EngineManager {
public:
    // Anchors every path in this class off the running executable's own
    // location and makes sure the user-facing engines/ folder exists,
    // creating it on first run. Call once at startup with argv[0].
    void init(const std::string& executableArgv0);

    std::string enginesFolderPath() const { return enginesFolder_; }
    std::string builtinEngineFolderPath() const { return builtinFolder_; }

    // The buildin_engine subfolder name this platform's binary is expected
    // to live under, e.g. "linux_x86_64", "windows_arm64", "macos".
    // Doesn't need a running instance — pure detection logic.
    static std::string detectPlatformFolderName();

    // Re-lists both folders for executable files. Anything gone since the
    // last scan has its saved per-engine option values pruned from disk
    // (see settings_persistence). Newly found engines start unqueried —
    // their options are fetched lazily via queryOptions(), not on scan,
    // so rescanning never launches a pile of engine processes at once.
    void rescan();

    const std::vector<EngineInfo>& engines() const { return engines_; }
    EngineInfo* find(const std::string& id);
    const EngineInfo* find(const std::string& id) const;

    // Runs the "uci" handshake against `id` just long enough to learn its
    // options, then closes that probe connection. No-op (returns true)
    // if it was already queried. Returns false with `error` set if the
    // engine couldn't be launched or never completed the handshake.
    bool queryOptions(const std::string& id, std::string& error);

    // Values the user has actually set for this engine (option name ->
    // string value), read from disk. Options with no stored value simply
    // aren't in this map — callers fall back to the spec's own default.
    std::map<std::string, std::string> optionValuesFor(const std::string& id) const;

    // Persists one option's value immediately (autosave — there's no
    // separate "save" step, matching how Theme/Settings already work).
    void setOptionValue(const std::string& id, const std::string& optionName, const std::string& value);

    std::string defaultEngineId() const { return defaultEngineId_; }
    void setDefaultEngineId(const std::string& id);

private:
    std::string enginesFolder_;
    std::string builtinFolder_;
    std::vector<EngineInfo> engines_;
    std::string defaultEngineId_;

    void scanFolder(const std::string& folder, bool builtin);
};

} // namespace chess
