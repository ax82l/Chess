// engine_types.hpp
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
// Plain data shared between EngineManager (discovery/persistence) and
// UciEngine (the live process) — kept dependency-free on purpose so either
// side can be included without pulling the other one in.
#pragma once
#include <string>
#include <vector>

namespace chess {

// Mirrors the five option kinds a UCI "option name ... type ..." line can
// declare. Button options carry no value; everything else does.
enum class UciOptionType { Check, Spin, Combo, Button, String };

inline std::string uciOptionTypeName(UciOptionType t) {
    switch (t) {
        case UciOptionType::Check:  return "check";
        case UciOptionType::Spin:   return "spin";
        case UciOptionType::Combo:  return "combo";
        case UciOptionType::Button: return "button";
        case UciOptionType::String: return "string";
    }
    return "string";
}

// One option an engine advertised during its "uci" handshake. Name and
// default come straight from the engine — this app never invents or
// renames anything, it only lays the values out and lets the user change
// them (per the design: we build the UI from what `uci` reports).
struct UciOptionSpec {
    std::string name;
    UciOptionType type = UciOptionType::String;
    std::string defaultValue;
    long min = 0;
    long max = 0;
    std::vector<std::string> comboVars; // only meaningful for Combo
};

// One engine we know about, whether it's been queried yet or not.
struct EngineInfo {
    // Filesystem-stable key used everywhere persisted settings are keyed
    // (never the full path, so relocating the binary doesn't orphan its
    // saved options): the executable's filename, sanitized.
    std::string id;
    std::string displayName;   // from "id name"; falls back to the filename until queried
    std::string author;        // from "id author"
    std::string path;          // full path to the executable
    bool builtin = false;      // true for anything under buildin_engine/
    bool queried = false;      // true once we've actually run `uci` on it
    std::vector<UciOptionSpec> options;
};

} // namespace chess
