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

// Resets ctx.repetitionKeys to just the current ctx.board position. Call
// this whenever ctx.board is replaced wholesale (new game).
void resetRepetitionHistory(AppContext& ctx);

void commitMove(AppContext& ctx, const Move& move, const std::vector<Move>& legalMoves);
void undoLastMove(AppContext& ctx);
void redoLastMove(AppContext& ctx);

// Drives PvE/EvE engine turns forward one step (non-blocking). Every move
// the engine proposes is checked against the board's own legal-move list
// before being played — the UI never plays a move just because an engine
// said so.
void pumpEngineTurn(AppContext& ctx);

void startEngineGame(AppContext& ctx, CommandRouter& router, GameMode mode);

// Ensures ctx.activeEngineSession is a live connection to the default
// engine (Default slot). Used by /sendraw and as the Hint fallback in PvP.
bool ensureDefaultEngineSession(AppContext& ctx, std::string& error);

CommandOutcome runHint(AppContext& ctx);

}
