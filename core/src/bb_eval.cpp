// bb_eval.cpp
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
#include "bb_eval.hpp"
#include <algorithm>

namespace chess::bb {

namespace {

const int PST_PAWN[64] = {
     0,  0,  0,  0,  0,  0,  0,  0,
    50, 50, 50, 50, 50, 50, 50, 50,
    10, 10, 20, 30, 30, 20, 10, 10,
     5,  5, 10, 25, 25, 10,  5,  5,
     0,  0,  0, 20, 20,  0,  0,  0,
     5, -5,-10,  0,  0,-10, -5,  5,
     5, 10, 10,-20,-20, 10, 10,  5,
     0,  0,  0,  0,  0,  0,  0,  0};

const int PST_KNIGHT[64] = {
    -50,-40,-30,-30,-30,-30,-40,-50,
    -40,-20,  0,  0,  0,  0,-20,-40,
    -30,  0, 10, 15, 15, 10,  0,-30,
    -30,  5, 15, 20, 20, 15,  5,-30,
    -30,  0, 15, 20, 20, 15,  0,-30,
    -30,  5, 10, 15, 15, 10,  5,-30,
    -40,-20,  0,  5,  5,  0,-20,-40,
    -50,-40,-30,-30,-30,-30,-40,-50};

const int PST_BISHOP[64] = {
    -20,-10,-10,-10,-10,-10,-10,-20,
    -10,  0,  0,  0,  0,  0,  0,-10,
    -10,  0,  5, 10, 10,  5,  0,-10,
    -10,  5,  5, 10, 10,  5,  5,-10,
    -10,  0, 10, 10, 10, 10,  0,-10,
    -10, 10, 10, 10, 10, 10, 10,-10,
    -10,  5,  0,  0,  0,  0,  5,-10,
    -20,-10,-10,-10,-10,-10,-10,-20};

const int PST_ROOK[64] = {
      0,  0,  0,  0,  0,  0,  0,  0,
      5, 10, 10, 10, 10, 10, 10,  5,
     -5,  0,  0,  0,  0,  0,  0, -5,
     -5,  0,  0,  0,  0,  0,  0, -5,
     -5,  0,  0,  0,  0,  0,  0, -5,
     -5,  0,  0,  0,  0,  0,  0, -5,
     -5,  0,  0,  0,  0,  0,  0, -5,
      0,  0,  0,  5,  5,  0,  0,  0};

const int PST_QUEEN[64] = {
    -20,-10,-10, -5, -5,-10,-10,-20,
    -10,  0,  0,  0,  0,  0,  0,-10,
    -10,  0,  5,  5,  5,  5,  0,-10,
     -5,  0,  5,  5,  5,  5,  0, -5,
      0,  0,  5,  5,  5,  5,  0, -5,
    -10,  5,  5,  5,  5,  5,  0,-10,
    -10,  0,  5,  0,  0,  0,  0,-10,
    -20,-10,-10, -5, -5,-10,-10,-20};

const int PST_KING_MG[64] = {
    -30,-40,-40,-50,-50,-40,-40,-30,
    -30,-40,-40,-50,-50,-40,-40,-30,
    -30,-40,-40,-50,-50,-40,-40,-30,
    -30,-40,-40,-50,-50,-40,-40,-30,
    -20,-30,-30,-40,-40,-30,-30,-20,
    -10,-20,-20,-20,-20,-20,-20,-10,
     20, 20,  0,  0,  0,  0, 20, 20,
     20, 30, 10,  0,  0, 10, 30, 20};

const int PST_KING_EG[64] = {
    -50,-40,-30,-20,-20,-30,-40,-50,
    -30,-20,-10,  0,  0,-10,-20,-30,
    -30,-10, 20, 30, 30, 20,-10,-30,
    -30,-10, 30, 40, 40, 30,-10,-30,
    -30,-10, 30, 40, 40, 30,-10,-30,
    -30,-10, 20, 30, 30, 20,-10,-30,
    -30,-30,  0,  0,  0,  0,-30,-30,
    -50,-30,-30,-30,-30,-30,-30,-50};

const int* const PST[5] = {PST_PAWN, PST_KNIGHT, PST_BISHOP, PST_ROOK, PST_QUEEN};
const int PASSED_BONUS[8] = {0, 5, 10, 20, 40, 70, 120, 0};
const int MOBILITY_WEIGHT[6] = {0, 4, 4, 2, 1, 0};

struct EvalTables {
    Bitboard passedMask[2][64];
    Bitboard adjacent[8];
    EvalTables() {
        for (int f = 0; f < 8; f++) adjacent[f] = (f > 0 ? fileBB(f - 1) : 0) | (f < 7 ? fileBB(f + 1) : 0);
        for (int sq = 0; sq < 64; sq++) {
            int f = fileIdx(sq), r = rankIdx(sq);
            Bitboard files = fileBB(f) | adjacent[f];
            Bitboard up = 0, down = 0;
            for (int i = r + 1; i < 8; i++) up |= rankBB(i);
            for (int i = 0; i < r; i++) down |= rankBB(i);
            passedMask[WHITE_SIDE][sq] = files & up;
            passedMask[BLACK_SIDE][sq] = files & down;
        }
    }
};

const EvalTables TABLES;

Bitboard forwardMask(int side, int sq) { return TABLES.passedMask[side][sq]; }

int sideScore(const Position& pos, int side, int phase) {
    const int them = side ^ 1;
    const Bitboard occ = pos.occupied();
    const Bitboard own = pos.pieces(side);
    int mg = 0, eg = 0;

    for (int kind = PAWN_K; kind <= QUEEN_K; kind++) {
        Bitboard bb = pos.pieces(side, kind);
        while (bb) {
            int sq = popLsb(bb);
            int idx = side == WHITE_SIDE ? (sq ^ 56) : sq;
            int v = kindValue(kind) + PST[kind][idx];
            mg += v;
            eg += v;
            if (kind != PAWN_K) {
                int mob = popcount(attacks::ofKind(kind, sq, occ) & ~own);
                mg += MOBILITY_WEIGHT[kind] * mob;
                eg += MOBILITY_WEIGHT[kind] * mob;
            }
            if (kind == ROOK_K) {
                Bitboard fileMask = fileBB(fileIdx(sq));
                bool ownPawns = (pos.pieces(side, PAWN_K) & fileMask) != 0;
                bool theirPawns = (pos.pieces(them, PAWN_K) & fileMask) != 0;
                if (!ownPawns && !theirPawns) { mg += 20; eg += 10; }
                else if (!ownPawns) { mg += 10; eg += 5; }
            }
        }
    }

    Bitboard pawns = pos.pieces(side, PAWN_K);
    Bitboard enemyPawns = pos.pieces(them, PAWN_K);
    Bitboard pb = pawns;
    while (pb) {
        int sq = popLsb(pb);
        int rel = side == WHITE_SIDE ? rankIdx(sq) : 7 - rankIdx(sq);
        if (!(forwardMask(side, sq) & enemyPawns) && !(fileBB(fileIdx(sq)) & forwardMask(side, sq) & pawns)) {
            mg += PASSED_BONUS[rel] / 2;
            eg += PASSED_BONUS[rel];
        }
        if (!(TABLES.adjacent[fileIdx(sq)] & pawns)) { mg -= 8; eg -= 12; }
    }
    {
        Bitboard fill = pawns >> 8;
        fill |= fill >> 8;
        fill |= fill >> 16;
        fill |= fill >> 32;
        int doubled = popcount(pawns & fill);
        mg -= 10 * doubled;
        eg -= 15 * doubled;
    }
    if (popcount(pos.pieces(side, BISHOP_K)) >= 2) { mg += 30; eg += 45; }

    int ksq = pos.kingSquare(side);
    int kidx = side == WHITE_SIDE ? (ksq ^ 56) : ksq;
    mg += PST_KING_MG[kidx];
    eg += PST_KING_EG[kidx];

    int kf = fileIdx(ksq), kr = rankIdx(ksq);
    int shield = 0;
    for (int df = -1; df <= 1; df++) {
        int f = kf + df;
        if (f < 0 || f > 7) continue;
        for (int step = 1; step <= 2; step++) {
            int r = side == WHITE_SIDE ? kr + step : kr - step;
            if (r < 0 || r > 7) continue;
            if (pawns & bit(makeSq(f, r))) { shield += (step == 1 ? 10 : 5); break; }
        }
    }
    mg += shield;

    return (mg * phase + eg * (256 - phase)) / 256;
}

}

int gamePhase(const Position& pos) {
    int npm = pos.nonPawnMaterial(WHITE_SIDE) + pos.nonPawnMaterial(BLACK_SIDE);
    return std::min(256, npm * 256 / 6200);
}

int materialBalance(const Position& pos, int side) {
    int total = 0;
    for (int kind = PAWN_K; kind <= QUEEN_K; kind++) {
        total += kindValue(kind) * (popcount(pos.pieces(side, kind)) - popcount(pos.pieces(side ^ 1, kind)));
    }
    return total;
}

bool isPassedPawn(const Position& pos, int side, int sq) {
    return !(forwardMask(side, sq) & pos.pieces(side ^ 1, PAWN_K));
}

int evaluate(const Position& pos) {
    int phase = gamePhase(pos);
    int score = sideScore(pos, WHITE_SIDE, phase) - sideScore(pos, BLACK_SIDE, phase);
    int stm = pos.side() == WHITE_SIDE ? score : -score;
    return stm + 10;
}

}
