// settings_persistence.hpp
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
#include "app_state.hpp"
#include "engine_types.hpp"
#include <map>
#include <vector>

namespace chess {

std::string settingsFilePath();

bool saveSettings(const Settings& settings);

bool loadSettings(Settings& settings);

bool saveGameRules(const GameRules& rules);

bool loadGameRules(GameRules& rules);

std::map<std::string, std::string> loadEngineOptionValues(const std::string& engineId);
bool saveEngineOptionValue(const std::string& engineId, const std::string& optionName, const std::string& value);

bool pruneEngineOptions(const std::vector<std::string>& presentEngineIds);

// Per-slot (role) Depth/Think time/Show info — see engine_slots.hpp. Kept
// independent per role so e.g. the same engine chosen for both EvE sides
// can still have different search settings for White and Black.
EngineGameSettings loadEngineSlotSettings(const std::string& slotKey);
bool saveEngineSlotSettings(const std::string& slotKey, const EngineGameSettings& settings);

std::string loadDefaultEngineId();
bool saveDefaultEngineId(const std::string& engineId);

}
