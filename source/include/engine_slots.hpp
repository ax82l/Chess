// engine_slots.hpp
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
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "engine_types.hpp"
#include "move.hpp"
#include "uci_engine.hpp"

namespace chess {

// A "slot" is a role that needs its own engine + its own Depth/Think time/
// Show info — independently of which engine executable is picked for it.
// This is what lets the same engine be chosen for both EvE sides (or as
// both the PvE opponent and the Analysis engine) while keeping separate
// search settings for each.
enum class EngineSlot { Default, Pve, EveWhite, EveBlack, Analysis };

std::string engineSlotKey(EngineSlot slot);
std::string engineSlotLabel(EngineSlot slot);

EngineGameSettings loadSlotSettings(EngineSlot slot);
bool saveSlotSettings(EngineSlot slot, const EngineGameSettings& settings);

// Connects a fresh UciEngine for `engineId`, applying that engine's saved
// UCI option values. Returns nullptr and fills `error` on failure. This is
// the single place a game/hint/eval engine gets spawned, so behavior is
// consistent everywhere.
class EngineManager;
std::unique_ptr<UciEngine> connectEngineById(EngineManager& manager, const std::string& engineId, std::string& error);

// "Never trust the engine": looks up `uciMove` among `legalMoves` and
// returns the matching Move only if it is actually legal right now.
std::optional<Move> validateEngineMove(const std::string& uciMove, const std::vector<Move>& legalMoves);

}
