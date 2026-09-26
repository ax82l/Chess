// notation.hpp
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
// Converts between Move objects and human-typed algebraic notation
// (e.g. "e4", "Nf3", "exd5", "O-O", "Qxh7+", "e8=Q").
#pragma once
#include <optional>
#include <string>
#include <vector>
#include "board.hpp"
#include "move.hpp"

namespace chess {

// Produces the SAN string for `move`, given the position it's played from
// and the full list of legal moves in that position (needed to know whether
// disambiguation like "Nbd2" vs "Nfd2" is required).
std::string moveToSAN(const Board& board, const Move& move, const std::vector<Move>& legalMoves);

// Parses user input (e.g. "e4", "Nf3", "O-O") against the list of legal
// moves and returns the matching Move, or std::nullopt if none matches.
// Accepts input with or without check/mate suffixes ("+", "#").
std::optional<Move> parseUserMove(const std::string& input, const std::vector<Move>& legalMoves,
                                    const Board& board);

// Fills in givesCheck/givesCheckmate on each move in `legalMoves` by trying
// it on a scratch copy of `board`. Needed before printing SAN (for the "+"
// / "#" suffix) and before using a move to compute the check highlight.
void annotateCheckFlags(const Board& board, std::vector<Move>& legalMoves);

} // namespace chess
