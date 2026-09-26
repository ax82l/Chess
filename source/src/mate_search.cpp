// mate_search.cpp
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
#include "mate_search.hpp"
#include <algorithm>

namespace chess {
namespace {

// Cheap move ordering: captures first (free — no board mutation needed),
// then everything else. This alone gives most of the pruning benefit;
// annotating "gives check" would need a make/isInCheck/unmake per move
// just to sort with, which costs far more than it saves at this scale.
void orderMoves(std::vector<Move>& moves) {
    std::stable_sort(moves.begin(), moves.end(), [](const Move& a, const Move& b) {
        return a.isCapture() && !b.isCapture();
    });
}

// Threaded through the whole recursive search by reference. The clock is
// only actually read every 1024 node visits (checking it every single node
// would itself become a meaningful chunk of the budget), so `expired` can
// lag the true deadline slightly — fine for a soft real-time budget like
// this one.
struct SearchState {
    std::chrono::steady_clock::time_point deadline;
    long maxNodes;
    long nodesVisited = 0;
    bool expired = false;

    bool checkExpired() {
        if (expired) return true;
        if (++nodesVisited >= maxNodes) { expired = true; return true; }
        if ((nodesVisited & 0x3FF) == 0 && std::chrono::steady_clock::now() >= deadline) {
            expired = true;
        }
        return expired;
    }
};

// AND/OR search. Returns true if the side to move can force mate within
// `movesLeft` of their own moves; fills `pv` with the full line on
// success. Charges one "visit" per invocation right at the top, before any
// work happens, so a node that returns early (e.g. because the budget just
// ran out) never does unbounded work first — the cost per node is capped
// to roughly one generateLegalMoves() call either way.
bool canForceMate(Board& board, int movesLeft, std::vector<Move>& pv, SearchState& state) {
    if (state.checkExpired()) return false;

    std::vector<Move> ourMoves = board.generateLegalMoves();
    orderMoves(ourMoves);

    for (const Move& m : ourMoves) {
        if (state.expired) return false;

        UndoInfo u1;
        board.makeMove(m, u1);

        Color defender = board.sideToMove();
        bool defenderInCheck = board.isInCheck(defender);
        std::vector<Move> defenderMoves = board.generateLegalMoves();

        bool thisMoveMates = false;
        std::vector<Move> childPv;

        if (defenderMoves.empty()) {
            if (defenderInCheck) {
                thisMoveMates = true; // immediate checkmate, childPv stays empty
            }
            // else: stalemate — this move fails to mate, try the next one
        } else if (movesLeft > 1) {
            // AND node: every single defender reply must still be a forced
            // mate in (movesLeft - 1) for us, or this candidate move fails.
            bool allReplyLose = true;
            std::vector<Move> demonstrationLine;
            for (const Move& dm : defenderMoves) {
                if (state.checkExpired()) { board.unmakeMove(u1); return false; }
                UndoInfo u2;
                board.makeMove(dm, u2);
                std::vector<Move> subPv;
                bool ok = canForceMate(board, movesLeft - 1, subPv, state);
                board.unmakeMove(u2);
                if (!ok) { allReplyLose = false; break; } // defender escapes via this reply
                if (demonstrationLine.empty()) {
                    demonstrationLine.push_back(dm);
                    demonstrationLine.insert(demonstrationLine.end(), subPv.begin(), subPv.end());
                }
            }
            if (allReplyLose) {
                thisMoveMates = true;
                childPv = demonstrationLine;
            }
        }
        // else: movesLeft == 1 and the defender still has replies — this
        // move alone can't be mate, try the next candidate.

        board.unmakeMove(u1);

        if (thisMoveMates) {
            pv.clear();
            pv.push_back(m);
            pv.insert(pv.end(), childPv.begin(), childPv.end());
            return true;
        }
    }
    return false;
}

} // namespace

std::optional<MateSearchResult> findForcedMate(Board board, const MateSearchLimits& limits) {
    SearchState state;
    state.deadline = std::chrono::steady_clock::now() + limits.timeBudget;
    state.maxNodes = limits.maxNodes;

    for (int n = 1; n <= limits.maxOurMoves; n++) {
        std::vector<Move> pv;
        if (canForceMate(board, n, pv, state)) {
            MateSearchResult result;
            result.line = pv;
            result.mateInMoves = n;
            return result;
        }
        if (state.expired) break;
    }
    return std::nullopt;
}

} // namespace chess
