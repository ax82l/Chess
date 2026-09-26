// chess_types.hpp
//*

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
// Basic shared types used across the whole engine: colors, piece kinds,
// squares and a lightweight Piece struct. Kept dependency-free so every
// other module (board, notation, engines, ui) can include it safely.
#pragma once
#include <cstdint>
#include <string>

namespace chess {

enum class Color : uint8_t { WHITE, BLACK, NONE };

inline Color opposite(Color c) {
    if (c == Color::WHITE) return Color::BLACK;
    if (c == Color::BLACK) return Color::WHITE;
    return Color::NONE;
}

enum class PieceType : uint8_t { NONE, PAWN, KNIGHT, BISHOP, ROOK, QUEEN, KING };

struct Piece {
    PieceType type = PieceType::NONE;
    Color color = Color::NONE;

    bool isEmpty() const { return type == PieceType::NONE; }
};

// Squares are indexed 0..63, 0 = a1, 7 = h1, 56 = a8, 63 = h8 (little-endian rank-file).
using Square = int;
constexpr Square NO_SQUARE = -1;

inline int fileOf(Square sq) { return sq % 8; }   // 0 = a, 7 = h
inline int rankOf(Square sq) { return sq / 8; }   // 0 = rank 1, 7 = rank 8
inline Square makeSquare(int file, int rank) { return rank * 8 + file; }

inline bool onBoard(int file, int rank) {
    return file >= 0 && file < 8 && rank >= 0 && rank < 8;
}

// "e4" -> square index. Returns NO_SQUARE on bad input.
inline Square squareFromString(const std::string& s) {
    if (s.size() != 2) return NO_SQUARE;
    int file = s[0] - 'a';
    int rank = s[1] - '1';
    if (!onBoard(file, rank)) return NO_SQUARE;
    return makeSquare(file, rank);
}

// square index -> "e4"
inline std::string squareToString(Square sq) {
    std::string s;
    s += static_cast<char>('a' + fileOf(sq));
    s += static_cast<char>('1' + rankOf(sq));
    return s;
}

inline char pieceToChar(PieceType t) {
    switch (t) {
        case PieceType::PAWN:   return 'P';
        case PieceType::KNIGHT: return 'N';
        case PieceType::BISHOP: return 'B';
        case PieceType::ROOK:   return 'R';
        case PieceType::QUEEN:  return 'Q';
        case PieceType::KING:   return 'K';
        default: return '?';
    }
}

inline PieceType charToPieceType(char c) {
    switch (toupper(c)) {
        case 'N': return PieceType::KNIGHT;
        case 'B': return PieceType::BISHOP;
        case 'R': return PieceType::ROOK;
        case 'Q': return PieceType::QUEEN;
        case 'K': return PieceType::KING;
        default:  return PieceType::NONE;
    }
}

} // namespace chess
