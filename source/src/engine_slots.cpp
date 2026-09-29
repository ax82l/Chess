#include "engine_slots.hpp"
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

EngineGameSettings loadSlotSettings(EngineSlot slot) {
    return loadEngineSlotSettings(engineSlotKey(slot));
}

bool saveSlotSettings(EngineSlot slot, const EngineGameSettings& settings) {
    return saveEngineSlotSettings(engineSlotKey(slot), settings);
}

std::unique_ptr<UciEngine> connectEngineById(EngineManager& manager, const std::string& engineId, std::string& error) {
    if (engineId.empty()) { error = "No engine chosen."; return nullptr; }
    EngineInfo* found = manager.find(engineId);
    if (!found) { error = "The chosen engine is no longer available."; return nullptr; }
    auto engine = std::make_unique<UciEngine>(*found);
    if (!engine->connect()) {
        error = "Couldn't start '" + found->displayName + "': " + engine->lastError();
        return nullptr;
    }
    for (const auto& [optName, value] : manager.optionValuesFor(engineId)) {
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
