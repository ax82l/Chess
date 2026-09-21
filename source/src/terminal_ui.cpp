// terminal_ui.cpp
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
#include "terminal_ui.hpp"
#include <iostream>
#include <string>
#include <cmath>
#include <algorithm>

namespace chess::ui {

namespace {
    bool g_useUnicode = true;

    // ANSI background colors for light/dark squares, reset code included.
    constexpr const char* BG_LIGHT = "\033[48;5;180m";
    constexpr const char* BG_DARK  = "\033[48;5;94m";
    constexpr const char* FG_WHITE_PIECE = "\033[38;5;231m\033[1m"; // bright bold
    constexpr const char* FG_BLACK_PIECE = "\033[38;5;16m\033[1m"; // near-black bold
    constexpr const char* RESET = "\033[0m";

    std::string glyphFor(const chess::Piece& p) {
        if (p.isEmpty()) return " ";
        if (!g_useUnicode) {
            char c = pieceToChar(p.type);
            return std::string(1, p.color == chess::Color::WHITE ? c : (char)tolower(c));
        }
        // Unicode chess glyphs. Note: filled glyphs are used for both colors
        // and colored via ANSI foreground, which renders more reliably across
        // terminal fonts than mixing outline/filled unicode variants.
        switch (p.type) {
            case chess::PieceType::KING:   return "\u265A";
            case chess::PieceType::QUEEN:  return "\u265B";
            case chess::PieceType::ROOK:   return "\u265C";
            case chess::PieceType::BISHOP: return "\u265D";
            case chess::PieceType::KNIGHT: return "\u265E";
            case chess::PieceType::PAWN:   return "\u265F";
            default: return " ";
        }
    }
}

void setUseUnicode(bool enabled) { g_useUnicode = enabled; }

void printBoard(const chess::Board& board, bool whiteAtBottom) {
    std::cout << "\n";
    for (int i = 0; i < 8; i++) {
        int rank = whiteAtBottom ? (7 - i) : i;
        std::cout << " " << (rank + 1) << " ";
        for (int j = 0; j < 8; j++) {
            int file = whiteAtBottom ? j : (7 - j);
            bool isLight = (file + rank) % 2 == 1;
            chess::Piece p = board.pieceAt(chess::makeSquare(file, rank));

            std::cout << (isLight ? BG_LIGHT : BG_DARK);
            std::cout << (p.color == chess::Color::WHITE ? FG_WHITE_PIECE : FG_BLACK_PIECE);
            std::cout << " " << glyphFor(p) << " " << RESET;
        }
        std::cout << "\n";
    }
    std::cout << "   ";
    for (int j = 0; j < 8; j++) {
        char file = whiteAtBottom ? ('a' + j) : ('h' - j);
        std::cout << " " << file << " ";
    }
    std::cout << "\n\n";
}

void printEvalBar(double scorePawns, bool isMateScore, int mateInMoves) {
    constexpr int WIDTH = 20;
    // Clamp a normal centipawn-ish score into the bar; mate scores just fill it.
    double clamped = std::clamp(scorePawns, -5.0, 5.0);
    int filled = isMateScore
        ? (mateInMoves > 0 ? WIDTH : 0)
        : static_cast<int>(std::round((clamped + 5.0) / 10.0 * WIDTH));

    std::cout << "[";
    for (int i = 0; i < WIDTH; i++) std::cout << (i < filled ? '#' : '-');
    std::cout << "] ";

    if (isMateScore) {
        std::cout << "Mate in " << std::abs(mateInMoves) << (mateInMoves > 0 ? " (white)" : " (black)");
    } else {
        std::cout << (scorePawns >= 0 ? "+" : "") << scorePawns;
    }
    std::cout << "\n";
}

} // namespace chess::ui
