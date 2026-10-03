// bb_types.hpp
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
#include <cstdint>
#include <string>
#include "chess_types.hpp"

namespace chess::bb {

using Bitboard = uint64_t;

enum Side : int { WHITE_SIDE = 0, BLACK_SIDE = 1 };
enum PieceKind : int { PAWN_K = 0, KNIGHT_K = 1, BISHOP_K = 2, ROOK_K = 3, QUEEN_K = 4, KING_K = 5, NO_KIND = 6 };
constexpr int NO_PIECE_CODE = 12;
constexpr int NO_SQ = -1;

constexpr Bitboard FILE_A_BB = 0x0101010101010101ULL;
constexpr Bitboard FILE_B_BB = FILE_A_BB << 1;
constexpr Bitboard FILE_G_BB = FILE_A_BB << 6;
constexpr Bitboard FILE_H_BB = FILE_A_BB << 7;
constexpr Bitboard RANK_1_BB = 0xFFULL;
constexpr Bitboard RANK_2_BB = RANK_1_BB << 8;
constexpr Bitboard RANK_3_BB = RANK_1_BB << 16;
constexpr Bitboard RANK_4_BB = RANK_1_BB << 24;
constexpr Bitboard RANK_5_BB = RANK_1_BB << 32;
constexpr Bitboard RANK_6_BB = RANK_1_BB << 40;
constexpr Bitboard RANK_7_BB = RANK_1_BB << 48;
constexpr Bitboard RANK_8_BB = RANK_1_BB << 56;
constexpr Bitboard LIGHT_SQUARES_BB = 0x55AA55AA55AA55AAULL;
constexpr Bitboard DARK_SQUARES_BB = ~LIGHT_SQUARES_BB;

constexpr Bitboard bit(int sq) { return 1ULL << sq; }
inline int popcount(Bitboard b) { return __builtin_popcountll(b); }
inline int lsb(Bitboard b) { return __builtin_ctzll(b); }
inline int msb(Bitboard b) { return 63 - __builtin_clzll(b); }
inline int popLsb(Bitboard& b) {
    int s = lsb(b);
    b &= b - 1;
    return s;
}
inline bool moreThanOne(Bitboard b) { return (b & (b - 1)) != 0; }

constexpr int fileIdx(int sq) { return sq & 7; }
constexpr int rankIdx(int sq) { return sq >> 3; }
constexpr int makeSq(int file, int rank) { return rank * 8 + file; }

constexpr Bitboard fileBB(int file) { return FILE_A_BB << file; }
constexpr Bitboard rankBB(int rank) { return RANK_1_BB << (8 * rank); }

constexpr Bitboard shiftNorth(Bitboard b) { return b << 8; }
constexpr Bitboard shiftSouth(Bitboard b) { return b >> 8; }
constexpr Bitboard shiftEast(Bitboard b) { return (b & ~FILE_H_BB) << 1; }
constexpr Bitboard shiftWest(Bitboard b) { return (b & ~FILE_A_BB) >> 1; }
constexpr Bitboard shiftNorthEast(Bitboard b) { return (b & ~FILE_H_BB) << 9; }
constexpr Bitboard shiftNorthWest(Bitboard b) { return (b & ~FILE_A_BB) << 7; }
constexpr Bitboard shiftSouthEast(Bitboard b) { return (b & ~FILE_H_BB) >> 7; }
constexpr Bitboard shiftSouthWest(Bitboard b) { return (b & ~FILE_A_BB) >> 9; }

constexpr int pieceCode(int side, int kind) { return side * 6 + kind; }
constexpr int sideOfCode(int code) { return code / 6; }
constexpr int kindOfCode(int code) { return code % 6; }

inline int sideIndex(Color c) { return c == Color::WHITE ? WHITE_SIDE : BLACK_SIDE; }
inline Color colorOfSide(int side) { return side == WHITE_SIDE ? Color::WHITE : Color::BLACK; }
inline int kindFromType(PieceType t) {
    switch (t) {
        case PieceType::PAWN: return PAWN_K;
        case PieceType::KNIGHT: return KNIGHT_K;
        case PieceType::BISHOP: return BISHOP_K;
        case PieceType::ROOK: return ROOK_K;
        case PieceType::QUEEN: return QUEEN_K;
        case PieceType::KING: return KING_K;
        default: return NO_KIND;
    }
}
inline PieceType typeFromKind(int k) {
    switch (k) {
        case PAWN_K: return PieceType::PAWN;
        case KNIGHT_K: return PieceType::KNIGHT;
        case BISHOP_K: return PieceType::BISHOP;
        case ROOK_K: return PieceType::ROOK;
        case QUEEN_K: return PieceType::QUEEN;
        case KING_K: return PieceType::KING;
        default: return PieceType::NONE;
    }
}

constexpr int kindValue(int kind) {
    constexpr int v[7] = {100, 320, 330, 500, 900, 0, 0};
    return v[kind];
}

constexpr int NO_MOVE_VALUE = 0;

struct Mv {
    uint16_t v = 0;

    static constexpr int QUIET = 0, DOUBLE_PUSH = 1, KING_CASTLE = 2, QUEEN_CASTLE = 3, CAPTURE = 4, EP = 5;
    static constexpr int PROMO_N = 8, PROMO_B = 9, PROMO_R = 10, PROMO_Q = 11;
    static constexpr int PROMO_CAP_N = 12, PROMO_CAP_B = 13, PROMO_CAP_R = 14, PROMO_CAP_Q = 15;

    constexpr Mv() = default;
    constexpr Mv(int from, int to, int flag) : v(static_cast<uint16_t>(from | (to << 6) | (flag << 12))) {}

    constexpr int from() const { return v & 63; }
    constexpr int to() const { return (v >> 6) & 63; }
    constexpr int flag() const { return v >> 12; }
    constexpr bool isNull() const { return v == 0; }
    constexpr bool isCapture() const { return (flag() & 4) != 0; }
    constexpr bool isPromotion() const { return (flag() & 8) != 0; }
    constexpr bool isEnPassant() const { return flag() == EP; }
    constexpr bool isCastle() const { return flag() == KING_CASTLE || flag() == QUEEN_CASTLE; }
    constexpr bool isDoublePush() const { return flag() == DOUBLE_PUSH; }
    constexpr int promoKind() const { return isPromotion() ? KNIGHT_K + (flag() & 3) : NO_KIND; }
    constexpr bool operator==(const Mv& o) const { return v == o.v; }
    constexpr bool operator!=(const Mv& o) const { return v != o.v; }
};

constexpr Mv NULL_MV{};

struct MoveList {
    Mv moves[256];
    int count = 0;
    void add(Mv m) { moves[count++] = m; }
    Mv* begin() { return moves; }
    Mv* end() { return moves + count; }
    const Mv* begin() const { return moves; }
    const Mv* end() const { return moves + count; }
    int size() const { return count; }
};

inline std::string squareName(int sq) {
    std::string s;
    s += static_cast<char>('a' + fileIdx(sq));
    s += static_cast<char>('1' + rankIdx(sq));
    return s;
}

}
