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
// Saves/loads both Settings (theme + preferences) and GameRules to a single
// plain key=value text file — no JSON dependency needed for something this
// small. The two halves of the file are read/written independently (each
// save re-reads the file first and only overwrites its own keys) so saving
// one never wipes out the other's last-saved values.
//
// Settings: autosaved on every change, loaded automatically once at startup.
// GameRules: saved and loaded ONLY when the user explicitly asks to (Game
// Rules screen), never automatically — by design.
#pragma once
#include "app_state.hpp"
#include <map>
#include <vector>

namespace chess {

// Returns the full path to the settings file (in the user's home
// directory), or an empty string if $HOME isn't set.
std::string settingsFilePath();

// Writes `settings` to disk. Returns false on any I/O failure.
bool saveSettings(const Settings& settings);

// Reads settings from disk into `settings` (only overwriting fields that
// are actually present in the file). Returns false if the file doesn't
// exist or couldn't be parsed — callers should just keep defaults then.
bool loadSettings(Settings& settings);

// Writes `rules` to disk (merged into the same file as Settings). Returns
// false on any I/O failure. Only ever called from an explicit user action.
bool saveGameRules(const GameRules& rules);

// Reads game rules from disk into `rules` (only overwriting fields actually
// present in the file). Returns false if the file doesn't exist, couldn't be
// parsed, or has no saved game-rules section yet.
bool loadGameRules(GameRules& rules);

// Per-engine UCI option values, stored under keys shaped like
// "engine_opt.<engineId>.<optionName>" so any number of engines' settings
// coexist in the same file without colliding. Autosaved on every change
// (no manual "save" step), matching Theme/Settings.
std::map<std::string, std::string> loadEngineOptionValues(const std::string& engineId);
bool saveEngineOptionValue(const std::string& engineId, const std::string& optionName, const std::string& value);

// Deletes every stored option value belonging to an engine that is NOT in
// `presentEngineIds`. Called after every rescan so removing an engine's
// executable also forgets its settings instead of leaving them orphaned.
bool pruneEngineOptions(const std::vector<std::string>& presentEngineIds);

std::string loadDefaultEngineId();
bool saveDefaultEngineId(const std::string& engineId);

} // namespace chess
