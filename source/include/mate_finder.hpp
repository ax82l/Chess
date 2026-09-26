// mate_finder.hpp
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
// Randomized, reverse-constructed generation of legal "mate in 1" positions:
// corner a king (own pieces and/or the board edge), drop an attacking piece
// that can reach it in exactly one move, and verify the WHOLE thing through
// the board's own real move generator (Board::generateLegalMoves /
// isInCheck) rather than any hand-rolled chess logic. Whatever comes out is
// therefore guaranteed legal, exactly as strong as the board's own rules.
//
// Used by the Theme screen's live preview (v0.3.0) and reusable later for
// Puzzles' easiest difficulty tier.
#pragma once
#include "board.hpp"
#include "move.hpp"
#include <optional>

namespace chess {

// `before`: the position right before the mating move (winner to move,
// loser NOT currently in check). `mateMove`: a legal move in `before` that
// delivers checkmate. `after`: the resulting position (loser in check, no
// legal reply) — this is what generateLegalMoves()/isInCheck() verified.
struct MateIn1 {
    Board before;
    Board after;
    Move mateMove;
    Color winner;
};

// Returns nullopt only if it exhausts maxAttempts without finding one
// (extremely unlikely — in practice this almost always succeeds well
// within its first attempt).
std::optional<MateIn1> generateRandomMateIn1(int maxAttempts = 300);

} // namespace chess
