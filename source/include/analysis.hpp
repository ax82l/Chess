// analysis.hpp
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
#include "terminal_input.hpp"

namespace chess {

// Clears the transient per-position UI state (hint arrow, info panel) but
// keeps the evaluation cache — Back/Forward restores a cached eval instead
// of silently dropping it.
void rebuildAnalysisAfterStep(AppContext& ctx);

void analysisBack(AppContext& ctx);
void analysisForward(AppContext& ctx);

// Discards the whole analysis session's history/cache and starts clean —
// call this whenever a brand new position is loaded (new analysis, FEN, SAN).
void resetAnalysisSession(AppContext& ctx);

void loadIntoAnalysis(AppContext& ctx, CommandRouter& router, bool isFen);

void handleAnalysisSetupKey(AppContext& ctx, CommandRouter& router, const input::KeyPress& kp);
void handleAnalysisKey(AppContext& ctx, CommandRouter& router, const input::KeyPress& kp, const std::vector<Move>& legalMoves);

// The /eval command body: runs the Analysis-slot engine on ctx.analysisBoard,
// validates the suggested move against real legal moves, and caches the
// result for the current ply so navigating away and back doesn't lose it.
CommandOutcome runAnalysisEval(AppContext& ctx);

}
