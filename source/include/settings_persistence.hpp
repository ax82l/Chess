// settings_persistence.hpp
// Chess by ax82l
//
// Saves/loads Settings (theme + future preferences) to a plain key=value
// text file — no JSON dependency needed for something this small. Save is
// an explicit action (Settings screen); load happens automatically once at
// startup, silently doing nothing if no file exists yet (first run).
#pragma once
#include "app_state.hpp"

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

} // namespace chess
