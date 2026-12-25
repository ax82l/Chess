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
#pragma once
#include <string>
#include <vector>

namespace chess {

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

struct UciOptionSpec {
    std::string name;
    UciOptionType type = UciOptionType::String;
    std::string defaultValue;
    long min = 0;
    long max = 0;
    std::vector<std::string> comboVars;
};

enum class EngineTimeSource { Engine, Ui, Hybrid };

inline std::string engineTimeSourceLabel(EngineTimeSource source) {
    switch (source) {
        case EngineTimeSource::Engine: return "Engine time";
        case EngineTimeSource::Ui:     return "UI time";
        case EngineTimeSource::Hybrid: return "Hybrid";
    }
    return "Engine time";
}

inline EngineTimeSource cycleEngineTimeSource(EngineTimeSource source, int direction) {
    int next = ((static_cast<int>(source) + direction) % 3 + 3) % 3;
    return static_cast<EngineTimeSource>(next);
}

struct EngineGameSettings {
    int depth = 0;
    int thinkTimeMs = 0;
    bool showInfo = false;
    EngineTimeSource timeSource = EngineTimeSource::Engine;
};

struct EngineInfo {

    std::string id;
    std::string displayName;
    std::string author;
    std::string path;
    bool builtin = false;
    bool queried = false;
    bool queryFailed = false;
    std::vector<UciOptionSpec> options;
};

}
