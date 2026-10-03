// bb_attacks.cpp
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
#include "bb_attacks.hpp"
#include <mutex>

namespace chess::bb::attacks {

Bitboard knightTable[64];
Bitboard kingTable[64];
Bitboard pawnTable[2][64];
Bitboard betweenTable[64][64];
Bitboard lineTable[64][64];
Magic rookMagics[64];
Magic bishopMagics[64];

namespace {

Bitboard rookTableStorage[0x19000];
Bitboard bishopTableStorage[0x1480];

struct Prng {
    uint64_t s;
    explicit Prng(uint64_t seed) : s(seed) {}
    uint64_t next() {
        s ^= s >> 12;
        s ^= s << 25;
        s ^= s >> 27;
        return s * 2685821657736338717ULL;
    }
    uint64_t sparse() { return next() & next() & next(); }
};

Bitboard slidingAttacks(int sq, Bitboard occ, const int (*dirs)[2]) {
    Bitboard result = 0;
    for (int d = 0; d < 4; d++) {
        int f = fileIdx(sq), r = rankIdx(sq);
        while (true) {
            f += dirs[d][0];
            r += dirs[d][1];
            if (f < 0 || f > 7 || r < 0 || r > 7) break;
            Bitboard b = bit(makeSq(f, r));
            result |= b;
            if (occ & b) break;
        }
    }
    return result;
}

const int ROOK_DIRS[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
const int BISHOP_DIRS[4][2] = {{1, 1}, {1, -1}, {-1, 1}, {-1, -1}};

void initMagics(Magic* magics, Bitboard* storage, const int (*dirs)[2]) {
    static const uint64_t seeds[8] = {728, 10316, 55013, 32803, 12281, 15100, 16645, 255};
    Bitboard occupancy[4096], reference[4096];
    int epoch[4096] = {};
    int attempt = 0;
    int size = 0;
    for (int sq = 0; sq < 64; sq++) {
        Bitboard edges = ((RANK_1_BB | RANK_8_BB) & ~rankBB(rankIdx(sq))) | ((FILE_A_BB | FILE_H_BB) & ~fileBB(fileIdx(sq)));
        Magic& m = magics[sq];
        m.mask = slidingAttacks(sq, 0, dirs) & ~edges;
        m.shift = 64 - popcount(m.mask);
        m.table = (sq == 0) ? storage : magics[sq - 1].table + size;
        Bitboard b = 0;
        size = 0;
        do {
            occupancy[size] = b;
            reference[size] = slidingAttacks(sq, b, dirs);
            size++;
            b = (b - m.mask) & m.mask;
        } while (b);
        Prng rng(seeds[rankIdx(sq)]);
        for (int i = 0; i < size;) {
            for (m.magic = 0; popcount((m.magic * m.mask) >> 56) < 6;) m.magic = rng.sparse();
            for (++attempt, i = 0; i < size; i++) {
                unsigned idx = m.index(occupancy[i]);
                if (epoch[idx] < attempt) {
                    epoch[idx] = attempt;
                    m.table[idx] = reference[i];
                } else if (m.table[idx] != reference[i]) {
                    break;
                }
            }
        }
    }
}

void doInit() {
    for (int sq = 0; sq < 64; sq++) {
        int f = fileIdx(sq), r = rankIdx(sq);
        Bitboard n = 0, k = 0;
        const int kn[8][2] = {{1, 2}, {2, 1}, {2, -1}, {1, -2}, {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}};
        for (auto& d : kn) if (onBoard(f + d[0], r + d[1])) n |= bit(makeSq(f + d[0], r + d[1]));
        for (int df = -1; df <= 1; df++)
            for (int dr = -1; dr <= 1; dr++)
                if ((df || dr) && onBoard(f + df, r + dr)) k |= bit(makeSq(f + df, r + dr));
        knightTable[sq] = n;
        kingTable[sq] = k;
        Bitboard b = bit(sq);
        pawnTable[WHITE_SIDE][sq] = shiftNorthEast(b) | shiftNorthWest(b);
        pawnTable[BLACK_SIDE][sq] = shiftSouthEast(b) | shiftSouthWest(b);
    }
    initMagics(rookMagics, rookTableStorage, ROOK_DIRS);
    initMagics(bishopMagics, bishopTableStorage, BISHOP_DIRS);
    for (int a = 0; a < 64; a++) {
        for (int b = 0; b < 64; b++) {
            betweenTable[a][b] = 0;
            lineTable[a][b] = 0;
            if (a == b) continue;
            if (rook(a, 0) & bit(b)) {
                betweenTable[a][b] = rook(a, bit(b)) & rook(b, bit(a));
                lineTable[a][b] = (rook(a, 0) & rook(b, 0)) | bit(a) | bit(b);
            } else if (bishop(a, 0) & bit(b)) {
                betweenTable[a][b] = bishop(a, bit(b)) & bishop(b, bit(a));
                lineTable[a][b] = (bishop(a, 0) & bishop(b, 0)) | bit(a) | bit(b);
            }
        }
    }
}

std::once_flag initFlag;

struct AutoInit {
    AutoInit() { init(); }
};

AutoInit autoInit;

}

void init() {
    std::call_once(initFlag, doInit);
}

}
