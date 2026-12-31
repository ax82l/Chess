// engine_slots.cpp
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
#include "engine_slots.hpp"
#include <map>
#include "logger.hpp"
#include "engine_manager.hpp"
#include "settings_persistence.hpp"
#include "move_utils.hpp"

namespace chess {

std::string engineSlotKey(EngineSlot slot) {
    switch (slot) {
        case EngineSlot::Default:   return "default";
        case EngineSlot::Pve:       return "pve";
        case EngineSlot::EveWhite:  return "eve_white";
        case EngineSlot::EveBlack:  return "eve_black";
        case EngineSlot::Analysis:  return "analysis";
    }
    return "default";
}

std::string engineSlotLabel(EngineSlot slot) {
    switch (slot) {
        case EngineSlot::Default:   return "Default engine";
        case EngineSlot::Pve:       return "PvE opponent";
        case EngineSlot::EveWhite:  return "White engine";
        case EngineSlot::EveBlack:  return "Black engine";
        case EngineSlot::Analysis:  return "Analysis engine";
    }
    return "Engine";
}

namespace {
    std::map<EngineSlot, EngineGameSettings> g_slotCache;
}

EngineGameSettings loadSlotSettings(EngineSlot slot) {
    auto found = g_slotCache.find(slot);
    if (found != g_slotCache.end()) return found->second;
    return g_slotCache[slot] = loadEngineSlotSettings(engineSlotKey(slot));
}

bool saveSlotSettings(EngineSlot slot, const EngineGameSettings& settings) {
    g_slotCache.erase(slot);
    return saveEngineSlotSettings(engineSlotKey(slot), settings);
}

std::unique_ptr<UciEngine> connectEngineById(EngineManager& manager, const std::string& engineId, std::string& error) {
    if (engineId.empty()) { error = "No engine chosen."; return nullptr; }
    EngineInfo* found = manager.find(engineId);
    if (!found) { error = "The chosen engine is no longer available."; return nullptr; }
    auto engine = std::make_unique<UciEngine>(*found);
    LOG_INFO("engine", "connecting to '" << engineId << "' (" << found->path << ")");
    if (!engine->connect()) {
        error = "Couldn't start '" + found->displayName + "': " + engine->lastError();
        LOG_ERROR("engine", "connect failed for '" << engineId << "': " << engine->lastError());
        return nullptr;
    }
    for (const auto& [optName, value] : manager.optionValuesFor(engineId)) {
        LOG_DEBUG("engine", engineId << ": option " << optName << " = " << value);
        engine->setOption(optName, value);
    }
    return engine;
}

std::optional<Move> validateEngineMove(const std::string& uciMove, const std::vector<Move>& legalMoves) {
    for (const Move& m : legalMoves) {
        if (moveToUci(m) == uciMove) return m;
    }
    return std::nullopt;
}

}
