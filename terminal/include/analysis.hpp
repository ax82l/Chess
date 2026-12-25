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

void rebuildAnalysisAfterStep(AppContext& ctx);

void analysisBack(AppContext& ctx);
void analysisForward(AppContext& ctx);

void resetAnalysisSession(AppContext& ctx);

void loadIntoAnalysis(AppContext& ctx, CommandRouter& router, bool isFen);

void handleAnalysisSetupKey(AppContext& ctx, CommandRouter& router, const input::KeyPress& kp);
void analysisPlayMove(AppContext& ctx, const Move& move, const std::vector<Move>& legalMoves);
void handleAnalysisKey(AppContext& ctx, CommandRouter& router, const input::KeyPress& kp, const std::vector<Move>& legalMoves);

CommandOutcome runAnalysisEval(AppContext& ctx);
void finishAnalysisEval(AppContext& ctx, const std::string& fen, UciEngine& engine, const EngineResult& result, bool alive);

}
