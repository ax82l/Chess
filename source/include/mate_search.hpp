// mate_search.hpp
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
// A specialized "does a forced mate exist, and if so what is it" search —
// NOT a general-purpose chess engine. It answers exactly one question: can
// the side to move force checkmate within N of their own moves, against
// EVERY legal defense? This is an AND/OR tree search (OR over our own
// candidate moves — we only need one that works; AND over the opponent's
// replies — all of them must lead to mate for the move to count), which
// needs no material/positional evaluation function at all to be correct.
//
// This is deliberately NOT meant to grow into a real playing engine —
// v0.3.0's plan is to import real UCI engines (Stockfish etc.) for actual
// play/eval/hints later, via Engine Settings. This module only powers
// Puzzle generation and the Theme screen's live preview.
#pragma once
#include "board.hpp"
#include "move.hpp"
#include <vector>
#include <optional>
#include <chrono>

namespace chess {

struct MateSearchLimits {
    // Cap on how many of the *searching side's own* moves the mate may
    // take (i.e. "mate in N" — N here). Total plies searched is up to
    // 2*maxOurMoves - 1.
    int maxOurMoves = 4;
    // Wall-clock budget for the whole search. This is the PRIMARY safety
    // valve: how expensive one generateLegalMoves() call is varies a lot
    // by position (an open, piece-sparse endgame-ish position can cost far
    // more per call than a crowded middlegame one), so a raw node count
    // alone doesn't translate to a predictable amount of real time.
    std::chrono::milliseconds timeBudget{150};
    // Hard backstop against pathological cases even within the time
    // budget (checked far less often than the clock, so it's cheap).
    long maxNodes = 20'000'000;
};

struct MateSearchResult {
    // Full principal variation: our move, their (forced) reply, our move,
    // ..., our final mating move. Odd-indexed entries (0, 2, 4, ...) are
    // ours; even... rather, index 0,2,4.. are the attacker's moves and
    // 1,3,5.. are the defender's, alternating, ending on an attacker move
    // that delivers checkmate.
    std::vector<Move> line;
    int mateInMoves = 0; // N — how many of the attacker's own moves it took
};

// Searches for a forced mate for board.sideToMove() within `limits`.
// Returns nullopt if none was found within the search budget (either
// because none exists at this depth, or time/nodes ran out first — the
// caller can't distinguish the two, which is fine for a generator that
// just retries a different position on failure).
std::optional<MateSearchResult> findForcedMate(Board board, const MateSearchLimits& limits = {});

} // namespace chess
