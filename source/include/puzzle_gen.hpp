// puzzle_gen.hpp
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
// Generates realistic, mid-game-looking, fully verified "mate in N" puzzles
// by playing out a random-but-legal game for a while (so the board ends up
// full of pieces the way a real game would, not a hand-built skeleton) and
// then handing the resulting position to mate_search to check whether a
// forced mate exists.
//
// Currently only used by the Theme screen's live preview (small N, needs
// to be fast). A full Puzzles feature is deferred until UCI engine import
// exists — a real engine is a far better judge/generator for that (mate
// search, eval swings, "only move" detection, etc.) than this module was
// ever meant to be; this one's scope is deliberately just the preview.
#pragma once
#include "board.hpp"
#include "move.hpp"
#include "mate_search.hpp"
#include <optional>
#include <chrono>

namespace chess {

struct GeneratedPuzzle {
    Board position;           // position to solve FROM (attacker to move)
    std::vector<Move> line;   // full solution: our move, their reply, ..., mate
    int mateInMoves = 0;      // N
    Color winner;
};

struct PuzzleGenParams {
    int minPlies = 10, maxPlies = 50;  // how long the random self-play game runs before checking
    int minOurMoves = 1;                // reject any find shallower than this (too easy for the target band)
    int maxOurMoves = 4;                // deepest mate to accept (see mate_search)
    std::chrono::milliseconds timePerAttempt{120}; // mate-search time budget per candidate position
    int maxCandidatePositions = 40;    // how many self-play positions to try before giving up
};

// Returns nullopt if it ran through maxCandidatePositions without finding a
// verified forced mate (caller should just try again — it's randomized).
std::optional<GeneratedPuzzle> generatePuzzle(const PuzzleGenParams& params = {});

} // namespace chess
