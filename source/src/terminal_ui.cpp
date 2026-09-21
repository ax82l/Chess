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
#include <sstream>
#include <algorithm>

namespace chess::ui {

namespace {
    bool g_useUnicode = true;
    constexpr const char* RESET = "\033[0m";
    constexpr const char* HIDE_CURSOR = "\033[?25l";
    constexpr const char* SHOW_CURSOR = "\033[?25h";
    constexpr const char* ENTER_ALT_SCREEN = "\033[?1049h";
    constexpr const char* LEAVE_ALT_SCREEN = "\033[?1049l";
    constexpr const char* CURSOR_HOME = "\033[H";
    constexpr const char* CLEAR_TO_END = "\033[0J";

    std::string glyphFor(const chess::Piece& p) {
        if (p.isEmpty()) return " ";
        if (!g_useUnicode) {
            char c = pieceToChar(p.type);
            return std::string(1, p.color == chess::Color::WHITE ? c : (char)tolower(c));
        }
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

    // Resolves the background color for one square, applying highlight
    // priority: check > last-move > plain theme color. Legal-move dots are
    // drawn separately on top (they don't change the background).
    RGB squareBackground(const Theme& theme, Square sq, const BoardHighlights& hl) {
        bool isLight = (fileOf(sq) + rankOf(sq)) % 2 == 1;
        RGB base = isLight ? theme.lightSquare : theme.darkSquare;

        if (hl.checkSquare.has_value() && *hl.checkSquare == sq) {
            return theme.checkColor();
        }
        if ((hl.lastMoveFrom.has_value() && *hl.lastMoveFrom == sq) ||
            (hl.lastMoveTo.has_value() && *hl.lastMoveTo == sq)) {
            return isLight ? theme.lastMoveLight() : theme.lastMoveDark();
        }
        return base;
    }

    bool isLegalDestination(Square sq, const BoardHighlights& hl) {
        return std::find(hl.legalDestinations.begin(), hl.legalDestinations.end(), sq)
               != hl.legalDestinations.end();
    }
}

void setUseUnicode(bool enabled) { g_useUnicode = enabled; }

void initScreen() {
    std::cout << ENTER_ALT_SCREEN << HIDE_CURSOR << std::flush;
}

void shutdownScreen() {
    std::cout << SHOW_CURSOR << LEAVE_ALT_SCREEN << std::flush;
}

void renderFrame(const AppContext& ctx, const Board& board, const BoardHighlights& hl, bool whiteAtBottom) {
    const Theme& theme = ctx.settings.theme;
    std::ostringstream out; // build the whole frame before printing once, avoids flicker

    out << CURSOR_HOME << CLEAR_TO_END;

    out << " Chess by ax82l  |  " << appStateName(ctx.state);
    if (ctx.settingsOpen) out << "  [Settings open]";
    out << "\n\n";

    for (int i = 0; i < 8; i++) {
        int rank = whiteAtBottom ? (7 - i) : i;
        out << " " << (rank + 1) << " ";
        for (int j = 0; j < 8; j++) {
            int file = whiteAtBottom ? j : (7 - j);
            Square sq = makeSquare(file, rank);
            Piece p = board.pieceAt(sq);

            RGB bg = squareBackground(theme, sq, hl);
            out << ansiBg(bg);

            if (p.isEmpty() && isLegalDestination(sq, hl)) {
                RGB dot = theme.legalMoveDot();
                out << " " << ansiFg(dot) << "\u25CF" << ansiBg(bg) << " ";
            } else {
                RGB fg = (p.color == Color::WHITE) ? RGB{255, 255, 255} : RGB{20, 20, 20};
                out << ansiFg(fg) << " " << glyphFor(p) << " ";
            }
            out << RESET;
        }
        out << "\n";
    }
    out << "   ";
    for (int j = 0; j < 8; j++) {
        char file = whiteAtBottom ? ('a' + j) : ('h' - j);
        out << " " << file << " ";
    }
    out << "\n\n";

    if (ctx.state == AppState::InGame && ctx.result == GameResult::ONGOING) {
        out << (board.sideToMove() == Color::WHITE ? "White" : "Black") << " to move.";
        if (board.isInCheck(board.sideToMove())) out << " (in check)";
        out << "\n";
    } else if (ctx.result != GameResult::ONGOING) {
        switch (ctx.result) {
            case GameResult::WHITE_WINS: out << "White wins"; break;
            case GameResult::BLACK_WINS: out << "Black wins"; break;
            case GameResult::DRAW: out << "Draw"; break;
            default: break;
        }
        if (!ctx.resultReason.empty()) out << " (" << ctx.resultReason << ")";
        out << ". Type /n for a new game.\n";
    }

    if (!ctx.statusMessage.empty()) {
        out << "\n" << ctx.statusMessage << "\n";
    }

    out << "\n> " << std::flush;
    std::cout << out.str() << std::flush;
}

} // namespace chess::ui
