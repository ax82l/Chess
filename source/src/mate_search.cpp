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

void orderMoves(std::vector<Move>& moves) {
    std::stable_sort(moves.begin(), moves.end(), [](const Move& a, const Move& b) {
        return a.isCapture() && !b.isCapture();
    });
}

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
                thisMoveMates = true;
            }

        } else if (movesLeft > 1) {

            bool allReplyLose = true;
            std::vector<Move> demonstrationLine;
            for (const Move& dm : defenderMoves) {
                if (state.checkExpired()) { board.unmakeMove(u1); return false; }
                UndoInfo u2;
                board.makeMove(dm, u2);
                std::vector<Move> subPv;
                bool ok = canForceMate(board, movesLeft - 1, subPv, state);
                board.unmakeMove(u2);
                if (!ok) { allReplyLose = false; break; }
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

}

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

}
