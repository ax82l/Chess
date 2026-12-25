// game_screen.hpp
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

Square moveCursor(Square cur, input::Key dir, bool whiteAtBottom);

void handleGameKey(AppContext& ctx, CommandRouter& router, const input::KeyPress& kp, const std::vector<Move>& legalMoves);

// Opens the promotion picker if from->to is a promotion move in `legalMoves`.
// Returns true when the picker was opened (the caller must not play a move).
bool openPromotionPickerIfNeeded(AppContext& ctx, Square from, Square to,
                                 const std::vector<Move>& legalMoves, bool inAnalysis);

// Handles keys while ctx.promotion.active. `analysisLegalMoves` is used for analysis mode.
void handlePromotionKey(AppContext& ctx, const input::KeyPress& kp,
                        const std::vector<Move>& gameLegalMoves, const std::vector<Move>& analysisLegalMoves);

void handleEditorKey(AppContext& ctx, CommandRouter& router, const input::KeyPress& kp);
void handleEditorCastlingKey(AppContext& ctx, const input::KeyPress& kp);

}
