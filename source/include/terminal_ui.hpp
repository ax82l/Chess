// terminal_ui.hpp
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
// Renders the board to the terminal using ANSI background colors and
// Unicode chess glyphs (falls back to ASCII letters if unicode is disabled).
#pragma once
#include "board.hpp"

namespace chess::ui {

// If false, uses ASCII letters (K Q R B N P / k q r b n p) instead of
// unicode glyphs. Useful for terminals/fonts that don't render them well.
void setUseUnicode(bool enabled);

// Prints the board with rank/file labels and alternating square colors.
// `whiteAtBottom` flips the board for playing as black.
void printBoard(const Board& board, bool whiteAtBottom = true);

// Prints a simple horizontal evaluation bar, e.g. "[#######-----] +1.4"
// or "[#############] #3" for mate-in-3 scores.
void printEvalBar(double scorePawns, bool isMateScore = false, int mateInMoves = 0);

} // namespace chess::ui
