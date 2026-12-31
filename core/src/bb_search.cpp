// bb_search.cpp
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
#include "bb_search.hpp"
#include "bb_eval.hpp"
#include <algorithm>
#include <cstring>

namespace chess::bb {

namespace {

constexpr int BOUND_EXACT = 0, BOUND_LOWER = 1, BOUND_UPPER = 2;

int toTT(int score, int ply) {
    if (score >= MATE_BOUND) return score + ply;
    if (score <= -MATE_BOUND) return score - ply;
    return score;
}

int fromTT(int score, int ply) {
    if (score >= MATE_BOUND) return score - ply;
    if (score <= -MATE_BOUND) return score + ply;
    return score;
}

}

Searcher::Searcher(int ttBits) {
    tt_.assign(static_cast<size_t>(1) << ttBits, TTEntry{});
    ttMask_ = (static_cast<uint64_t>(1) << ttBits) - 1;
    newGame();
}

void Searcher::clearTT() {
    std::fill(tt_.begin(), tt_.end(), TTEntry{});
}

void Searcher::newGame() {
    clearTT();
    std::memset(history_, 0, sizeof(history_));
    for (auto& k : killers_) { k[0] = NULL_MV; k[1] = NULL_MV; }
}

void Searcher::prepare(bool reliable, uint64_t nodeBudget) {
    if (reliable != ttReliable_) {
        clearTT();
        ttReliable_ = reliable;
    }
    reliable_ = reliable;
    stop_ = false;
    nodeLimit_ = nodeBudget ? nodes_ + nodeBudget : 0;
}

void Searcher::checkLimits() {
    if (nodeLimit_ && nodes_ >= nodeLimit_) stop_ = true;
    if (stopCb_ && stopCb_()) stop_ = true;
}

int Searcher::orderScore(const Position& pos, Mv m, Mv ttMove, int ply) const {
    if (m == ttMove) return 10000000;
    int from = m.from(), to = m.to();
    if (m.isCapture()) {
        int victim = m.isEnPassant() ? PAWN_K : kindOfCode(pos.pieceOn(to));
        int attacker = kindOfCode(pos.pieceOn(from));
        int s = 1000000 + kindValue(victim) * 16 - kindValue(attacker) / 10;
        if (m.isPromotion()) s += 50000;
        return s;
    }
    if (m.isPromotion()) return 900000 + (m.promoKind() == QUEEN_K ? 1000 : 0);
    if (m == killers_[ply][0]) return 800000;
    if (m == killers_[ply][1]) return 700000;
    return history_[pos.side()][from][to];
}

int Searcher::quiesce(Position& pos, int alpha, int beta, int ply) {
    nodes_++;
    if ((nodes_ & 1023) == 0) checkLimits();
    if (stop_) return 0;
    if (ply >= MAX_PLY - 1) return evaluate(pos);

    bool inCheck = pos.inCheck();
    int best;
    int stand = 0;
    if (inCheck) {
        best = -MATE_SCORE + ply;
    } else {
        stand = evaluate(pos);
        if (stand >= beta) return stand;
        if (stand > alpha) alpha = stand;
        best = stand;
        if (stand + 1100 < alpha) return alpha;
    }

    MoveList ml;
    pos.generate(ml, !inCheck);
    int scores[256];
    for (int i = 0; i < ml.size(); i++) scores[i] = orderScore(pos, ml.moves[i], NULL_MV, ply);

    for (int i = 0; i < ml.size(); i++) {
        int bi = i;
        for (int j = i + 1; j < ml.size(); j++) if (scores[j] > scores[bi]) bi = j;
        std::swap(scores[i], scores[bi]);
        std::swap(ml.moves[i], ml.moves[bi]);
        Mv m = ml.moves[i];
        if (!inCheck && !m.isPromotion()) {
            int victim = m.isEnPassant() ? PAWN_K : kindOfCode(pos.pieceOn(m.to()));
            if (stand + kindValue(victim) + 200 <= alpha) continue;
        }
        pos.makeMove(m);
        int score = -quiesce(pos, -beta, -alpha, ply + 1);
        pos.unmakeMove();
        if (stop_) return 0;
        if (score > best) {
            best = score;
            if (score > alpha) {
                alpha = score;
                if (score >= beta) return score;
            }
        }
    }
    return best;
}

int Searcher::negamax(Position& pos, int depth, int alpha, int beta, int ply, bool allowNull) {
    pvLen_[ply] = 0;
    if (stop_) return 0;
    nodes_++;
    if ((nodes_ & 1023) == 0) checkLimits();
    if (stop_) return 0;

    const bool pvNode = beta - alpha > 1;
    if (ply > 0) {
        if (pos.isRepetition() || pos.halfmoveClock() >= 100 || pos.isInsufficientMaterial()) return 0;
        alpha = std::max(alpha, -MATE_SCORE + ply);
        beta = std::min(beta, MATE_SCORE - ply - 1);
        if (alpha >= beta) return alpha;
    }
    if (ply >= MAX_PLY - 1) return evaluate(pos);

    const bool inCheck = pos.inCheck();
    if (inCheck) depth++;
    if (depth <= 0) return quiesce(pos, alpha, beta, ply);

    TTEntry& slot = tt_[pos.key() & ttMask_];
    Mv ttMove = NULL_MV;
    if (slot.key == pos.key() && slot.depth >= 0) {
        ttMove.v = slot.move;
        if (ply > 0 && !pvNode && slot.depth >= depth) {
            int s = fromTT(slot.score, ply);
            if (slot.bound == BOUND_EXACT) return s;
            if (slot.bound == BOUND_LOWER && s >= beta) return s;
            if (slot.bound == BOUND_UPPER && s <= alpha) return s;
        }
    }

    if (!reliable_ && !pvNode && !inCheck && allowNull && depth >= 3 && pos.nonPawnMaterial(pos.side()) > 0
        && beta < MATE_BOUND) {
        int stand = evaluate(pos);
        if (stand >= beta) {
            int r = 2 + depth / 4;
            pos.makeNullMove();
            int s = -negamax(pos, depth - 1 - r, -beta, -beta + 1, ply + 1, false);
            pos.unmakeNullMove();
            if (stop_) return 0;
            if (s >= beta) return s >= MATE_BOUND ? beta : s;
        }
    }

    MoveList ml;
    pos.generate(ml, false);
    if (ml.size() == 0) return inCheck ? -MATE_SCORE + ply : 0;

    int scores[256];
    for (int i = 0; i < ml.size(); i++) scores[i] = orderScore(pos, ml.moves[i], ttMove, ply);

    const int alphaOrig = alpha;
    int best = -INF_SCORE;
    Mv bestMove = NULL_MV;

    for (int i = 0; i < ml.size(); i++) {
        int bi = i;
        for (int j = i + 1; j < ml.size(); j++) if (scores[j] > scores[bi]) bi = j;
        std::swap(scores[i], scores[bi]);
        std::swap(ml.moves[i], ml.moves[bi]);
        Mv m = ml.moves[i];
        const bool quiet = !m.isCapture() && !m.isPromotion();

        pos.makeMove(m);
        const bool givesChk = pos.inCheck();
        int score;
        if (i == 0) {
            score = -negamax(pos, depth - 1, -beta, -alpha, ply + 1, true);
        } else {
            int reduction = 0;
            if (!reliable_ && depth >= 3 && i >= 4 && quiet && !inCheck && !givesChk) {
                reduction = (i >= 8 && depth >= 5) ? 2 : 1;
            }
            score = -negamax(pos, depth - 1 - reduction, -alpha - 1, -alpha, ply + 1, true);
            if (score > alpha && reduction > 0) score = -negamax(pos, depth - 1, -alpha - 1, -alpha, ply + 1, true);
            if (score > alpha && score < beta) score = -negamax(pos, depth - 1, -beta, -alpha, ply + 1, true);
        }
        pos.unmakeMove();
        if (stop_) return 0;

        if (score > best) {
            best = score;
            bestMove = m;
            if (score > alpha) {
                alpha = score;
                if (pvNode) {
                    pv_[ply][0] = m;
                    int len = pvLen_[ply + 1];
                    for (int k = 0; k < len; k++) pv_[ply][k + 1] = pv_[ply + 1][k];
                    pvLen_[ply] = len + 1;
                }
                if (score >= beta) {
                    if (quiet) {
                        if (killers_[ply][0] != m) { killers_[ply][1] = killers_[ply][0]; killers_[ply][0] = m; }
                        int& h = history_[pos.side()][m.from()][m.to()];
                        h = std::min(h + depth * depth, 600000);
                    }
                    break;
                }
            }
        }
    }

    slot.key = pos.key();
    slot.score = static_cast<int16_t>(toTT(best, ply));
    slot.move = bestMove.v;
    slot.depth = static_cast<int8_t>(std::min(depth, 100));
    slot.bound = best >= beta ? BOUND_LOWER : (best > alphaOrig ? BOUND_EXACT : BOUND_UPPER);
    return best;
}

SearchResult Searcher::search(Position& pos, const SearchLimits& limits) {
    prepare(limits.reliable, limits.nodes);
    SearchResult result;
    uint64_t startNodes = nodes_;

    MoveList root;
    pos.generate(root, false);
    if (root.size() == 0) {
        result.score = pos.inCheck() ? -MATE_SCORE : 0;
        return result;
    }
    result.best = root.moves[0];

    int maxDepth = std::min(limits.depth, MAX_PLY - 2);
    for (int d = 1; d <= maxDepth; d++) {
        int score = negamax(pos, d, -INF_SCORE, INF_SCORE, 0, false);
        if (stop_) {
            result.aborted = true;
            break;
        }
        if (pvLen_[0] > 0) {
            result.best = pv_[0][0];
            result.pv.assign(pv_[0], pv_[0] + pvLen_[0]);
        }
        result.score = score;
        result.depth = d;
        result.perDepth.push_back(DepthRecord{result.best, score});
        if (score >= MATE_BOUND && MATE_SCORE - score <= d) break;
        if (score <= -MATE_BOUND && MATE_SCORE + score <= d) break;
    }
    result.nodes = nodes_ - startNodes;
    return result;
}

int Searcher::scoreMove(Position& pos, Mv move, int depth, int alpha, int beta, uint64_t nodeBudget, bool reliable) {
    prepare(reliable, nodeBudget);
    pos.makeMove(move);
    int score;
    if (pos.isRepetition() || pos.halfmoveClock() >= 100 || pos.isInsufficientMaterial()) score = 0;
    else score = -negamax(pos, depth - 1, -beta, -alpha, 1, true);
    pos.unmakeMove();
    return stop_ ? 0 : score;
}

int Searcher::quiesceScore(Position& pos) {
    prepare(reliable_, 0);
    return quiesce(pos, -INF_SCORE, INF_SCORE, 0);
}

namespace {

using StopFn = std::function<bool()>;

bool attackerMates(Position& pos, int plies, bool quietAllowed, const StopFn& stop);

bool defenderLoses(Position& pos, int plies, bool quietAllowed, const StopFn& stop) {
    if (stop && stop()) return false;
    MoveList ml;
    pos.generate(ml, false);
    if (ml.size() == 0) return pos.inCheck();
    if (plies <= 0) return false;
    for (Mv m : ml) {
        pos.makeMove(m);
        bool ok = attackerMates(pos, plies - 1, quietAllowed, stop);
        pos.unmakeMove();
        if (!ok) return false;
    }
    return true;
}

bool attackerMates(Position& pos, int plies, bool quietAllowed, const StopFn& stop) {
    if (plies <= 0 || (stop && stop())) return false;
    MoveList ml;
    pos.generate(ml, false);
    for (int pass = 0; pass < 2; pass++) {
        for (Mv m : ml) {
            pos.makeMove(m);
            bool check = pos.inCheck();
            bool isMate = false;
            if (check && !pos.hasLegalMove()) isMate = true;
            bool consider = (pass == 0) ? check : (!check && quietAllowed);
            bool ok = false;
            if (isMate) ok = true;
            else if (consider && plies >= 3) ok = defenderLoses(pos, plies - 1, quietAllowed && plies <= 3, stop);
            pos.unmakeMove();
            if (ok) return true;
        }
    }
    return false;
}

}

bool canForceMate(Position& pos, int plies, const std::function<bool()>& stop) {
    if (plies % 2 == 0) plies--;
    return attackerMates(pos, plies, true, stop);
}

int shortestMate(Position& pos, int maxMoves) {
    for (int n = 1; n <= maxMoves; n++) {
        if (canForceMate(pos, 2 * n - 1)) return n;
    }
    return 0;
}

Mv bestDefence(Position& pos, int maxMoves) {
    MoveList ml;
    pos.generate(ml, false);
    Mv best = NULL_MV;
    int bestLen = -1;
    for (Mv m : ml) {
        pos.makeMove(m);
        int len;
        if (pos.isCheckmate()) len = -1;
        else {
            int n = shortestMate(pos, maxMoves);
            len = n == 0 ? maxMoves + 1 : n;
        }
        pos.unmakeMove();
        if (len > bestLen) {
            bestLen = len;
            best = m;
        }
    }
    return best;
}

}
