// bb_attacks.hpp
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
#pragma once
#include "bb_types.hpp"

namespace chess::bb::attacks {

void init();

extern Bitboard knightTable[64];
extern Bitboard kingTable[64];
extern Bitboard pawnTable[2][64];
extern Bitboard betweenTable[64][64];
extern Bitboard lineTable[64][64];

struct Magic {
    Bitboard mask;
    Bitboard magic;
    Bitboard* table;
    unsigned shift;
    unsigned index(Bitboard occ) const { return static_cast<unsigned>(((occ & mask) * magic) >> shift); }
};

extern Magic rookMagics[64];
extern Magic bishopMagics[64];

inline Bitboard knight(int sq) { return knightTable[sq]; }
inline Bitboard king(int sq) { return kingTable[sq]; }
inline Bitboard pawn(int side, int sq) { return pawnTable[side][sq]; }
inline Bitboard rook(int sq, Bitboard occ) { const Magic& m = rookMagics[sq]; return m.table[m.index(occ)]; }
inline Bitboard bishop(int sq, Bitboard occ) { const Magic& m = bishopMagics[sq]; return m.table[m.index(occ)]; }
inline Bitboard queen(int sq, Bitboard occ) { return rook(sq, occ) | bishop(sq, occ); }
inline Bitboard between(int a, int b) { return betweenTable[a][b]; }
inline Bitboard line(int a, int b) { return lineTable[a][b]; }
inline bool aligned(int a, int b, int c) { return (lineTable[a][b] & bit(c)) != 0; }

inline Bitboard ofKind(int kind, int sq, Bitboard occ) {
    switch (kind) {
        case KNIGHT_K: return knightTable[sq];
        case BISHOP_K: return bishop(sq, occ);
        case ROOK_K: return rook(sq, occ);
        case QUEEN_K: return queen(sq, occ);
        case KING_K: return kingTable[sq];
        default: return 0;
    }
}

}
