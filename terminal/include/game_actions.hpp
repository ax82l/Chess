// game_actions.hpp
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
#include "app_context.hpp"
#include "command.hpp"

namespace chess {

void resetRepetitionHistory(AppContext& ctx);

void refreshGameResult(AppContext& ctx);
void abandonEngineSearches(AppContext& ctx);

void commitMove(AppContext& ctx, const Move& move, const std::vector<Move>& legalMoves);
void undoLastMove(AppContext& ctx);
void redoLastMove(AppContext& ctx);
void undoForPlayer(AppContext& ctx);
void redoForPlayer(AppContext& ctx);

std::string boardLockReason(const AppContext& ctx);

void updateClock(AppContext& ctx);

void pumpEngineTurn(AppContext& ctx);

void applyEnginePosition(const AppContext& ctx, UciEngine& engine);

void armPendingSearch(AppContext& ctx, PendingSearchKind kind, PendingEngineRole role, UciEngine& engine,
                      const std::string& fen, const SearchLimits& limits);
void pumpPendingSearch(AppContext& ctx);
void cancelPendingSearch(AppContext& ctx, const std::string& message);

void startEngineGame(AppContext& ctx, CommandRouter& router, GameMode mode);

bool ensureDefaultEngineSession(AppContext& ctx, std::string& error);

CommandOutcome runHint(AppContext& ctx);

}
