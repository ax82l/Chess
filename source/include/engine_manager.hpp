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
#pragma once
#include "engine_types.hpp"
#include <map>
#include <string>
#include <vector>

namespace chess {

class EngineManager {
public:

    void init(const std::string& executableArgv0);

    std::string enginesFolderPath() const { return enginesFolder_; }
    std::string builtinEngineFolderPath() const { return builtinFolder_; }

    std::string exeDirectory() const { return exeDir_; }

    static std::string detectPlatformFolderName();

    void rescan();

    const std::vector<EngineInfo>& engines() const { return engines_; }
    EngineInfo* find(const std::string& id);
    const EngineInfo* find(const std::string& id) const;

    bool queryOptions(const std::string& id, std::string& error);

    std::map<std::string, std::string> optionValuesFor(const std::string& id) const;

    void setOptionValue(const std::string& id, const std::string& optionName, const std::string& value);

    EngineGameSettings gameSettings(const std::string& id) const;
    void setGameSettings(const std::string& id, const EngineGameSettings& settings);

    void queryAll();

    std::string defaultEngineId() const { return defaultEngineId_; }
    void setDefaultEngineId(const std::string& id);

private:
    std::string enginesFolder_;
    std::string builtinFolder_;
    std::string exeDir_;
    mutable std::map<std::string, EngineGameSettings> gameSettingsCache_;
    std::vector<EngineInfo> engines_;
    std::string defaultEngineId_;

    void scanFolder(const std::string& folder, bool builtin, int depth = 0);
};

}
