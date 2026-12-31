// board_svg.cpp - writes a random mate-in-1, after the mating move, as SVG.
// Copyright (C) 2026 ax82l. License: GPL-3.0-or-later.
#include "board.hpp"
#include "move_utils.hpp"
#include "puzzle_showcase.hpp"
#include <cstdint>
#include <iostream>
#include <random>

using namespace chess;

// Pieces drawn in a 45x45 box.
static const char* shape(PieceType t) {
    switch (t) {
    case PieceType::PAWN:   return "M22.5 9a6 6 0 0 1 3.6 10.8L30 23h-4c0 6 3 9 6 12H13c3-3 6-6 6-12h-4l3.9-3.2A6 6 0 0 1 22.5 9ZM11 35h23v5H11Z";
    case PieceType::ROOK:   return "M11 8h5v4h4V8h5v4h4V8h5v9l-4 3v12l4 3H11l4-3V20l-4-3ZM9 35h27v5H9Z";
    case PieceType::KNIGHT: return "M13 35c0-9 8-12 9-17l-8 5-5-4 8-10 2-4 4 4c8 1 12 9 12 26ZM10 35h28v5H10Z";
    case PieceType::BISHOP: return "M22.5 5a3 3 0 0 1 1.8 5.4C30 15 32 20 30 25l-3 4 3 6H15l3-6-3-4c-2-5 0-10 5.7-14.6A3 3 0 0 1 22.5 5ZM10 35h25v5H10Z";
    case PieceType::QUEEN:  return "M8 13l7 9 1-13 6.5 12L29 9l1 13 7-9-5 22H13ZM10 35h25v5H10Z";
    case PieceType::KING:   return "M20.5 4h4v3h3v4h-3v4c5-4 14-3 13 5-1 6-7 9-7 15H14.5c0-6-6-9-7-15-1-8 8-9 13-5v-4h-3V7h3ZM11 35h23v5H11Z";
    default: return "";
    }
}

int main() {
    std::mt19937_64 rng{std::random_device{}()};
    for (int attempt = 0; attempt < 1000; ++attempt) {
        auto showcase = puzzle::makeMateShowcase(rng);
        Board board;
        if (!showcase || !board.loadFEN(showcase->fenBefore)) continue;
        for (const Move& m : board.generateLegalMoves()) {
            if (moveToUci(m) != showcase->mateMoveUci) continue;
            UndoInfo undo;
            board.makeMove(m, undo);
            Square king = board.kingSquare(board.sideToMove());

            auto& o = std::cout;
            o << "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 408 408' width='408' height='408'>\n"
              << "<rect width='408' height='408' rx='8' fill='#5C3A21'/>\n";
            for (Square sq = 0; sq < 64; ++sq) {
                int x = 24 + fileOf(sq) * 45, y = 24 + (7 - rankOf(sq)) * 45;
                bool light = (fileOf(sq) + rankOf(sq)) % 2;
                const char* fill = light ? "#F0D9B5" : "#B58863";
                if (sq == m.from || sq == m.to) fill = light ? "#CDD26A" : "#AAA23A";
                if (sq == king) fill = "#D9453B";
                o << "<rect x='" << x << "' y='" << y << "' width='45' height='45' fill='" << fill << "'/>\n";
                Piece p = board.pieceAt(sq);
                if (p.isEmpty()) continue;
                bool white = p.color == Color::WHITE;
                o << "<path transform='translate(" << x << ' ' << y << ")' d='" << shape(p.type)
                  << "' fill='" << (white ? "#FFF8EC" : "#1E1A17") << "' stroke='" << (white ? "#1E1A17" : "#F0D9B5")
                  << "' stroke-width='1.2' stroke-linejoin='round'/>\n";
            }
            o << "<g fill='#F0D9B5' font-family='sans-serif' font-size='13' text-anchor='middle'>\n";
            for (int i = 0; i < 8; ++i) {
                o << "<text x='12' y='" << 51 + i * 45 << "'>" << 8 - i << "</text>"
                  << "<text x='" << 46 + i * 45 << "' y='401'>" << char('a' + i) << "</text>\n";
            }
            o << "</g>\n</svg>\n";
            return 0;
        }
    }
    std::cerr << "no position generated\n";
    return 1;
}
