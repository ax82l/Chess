// main.cpp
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
// v0.1.0: state machine (MainMenu / InGame / InEditor / InAnalysis-reserved)
// + a global Settings overlay, a slash-command router, and a fixed
// alternate-screen renderer with a fully derived color system.
#include <iostream>
#include <string>
#include "app_context.hpp"
#include "command.hpp"
#include "notation.hpp"
#include "terminal_ui.hpp"

using namespace chess;

namespace {

// Ensures the terminal's alternate screen buffer is always cleaned up,
// even if we exit early (Ctrl+D, an exception, etc.).
struct ScreenGuard {
    ScreenGuard() { ui::initScreen(); }
    ~ScreenGuard() { ui::shutdownScreen(); }
};

// Recomputes check/checkmate flags on a fresh legal-move list so SAN
// printing ("+"/"#") and the check highlight both stay accurate.
void annotateCheckFlags(const Board& board, std::vector<Move>& legalMoves) {
    for (Move& m : legalMoves) {
        Board scratch = board;
        UndoInfo undo;
        scratch.makeMove(m, undo);
        Color opponent = scratch.sideToMove();
        if (scratch.isInCheck(opponent)) {
            m.givesCheck = true;
            m.givesCheckmate = scratch.generateLegalMoves().empty();
        }
    }
}

} // namespace

int main() {
    AppContext ctx;
    ctx.statusMessage = "Welcome! Type /n to start a new game, or /help for a list of commands.";
    CommandRouter router;

    ScreenGuard screenGuard; // enters alt-screen now, restores terminal on any exit

    while (!ctx.quitRequested) {
        std::vector<Move> legalMoves;
        Board& activeBoard = (ctx.state == AppState::InEditor) ? ctx.editorBoard : ctx.board;
        ui::BoardHighlights highlights;

        if (ctx.state == AppState::InGame && ctx.result == GameResult::ONGOING) {
            legalMoves = ctx.board.generateLegalMoves();
            annotateCheckFlags(ctx.board, legalMoves);

            if (!ctx.history.empty()) {
                highlights.lastMoveFrom = ctx.history.back().move.from;
                highlights.lastMoveTo = ctx.history.back().move.to;
            }
            if (ctx.board.isInCheck(ctx.board.sideToMove())) {
                highlights.checkSquare = ctx.board.kingSquare(ctx.board.sideToMove());
            }
            if (ctx.rules.showLegalMoves) {
                for (const Move& m : legalMoves) highlights.legalDestinations.push_back(m.to);
            }

            // Detect end of game now so the very next render shows the result.
            if (legalMoves.empty()) {
                if (ctx.board.isInCheck(ctx.board.sideToMove())) {
                    ctx.result = (ctx.board.sideToMove() == Color::WHITE)
                        ? GameResult::BLACK_WINS : GameResult::WHITE_WINS;
                    ctx.resultReason = "checkmate";
                } else {
                    ctx.result = GameResult::DRAW;
                    ctx.resultReason = "stalemate";
                }
            }
        }

        ui::renderFrame(ctx, activeBoard, highlights);

        std::string input;
        if (!std::getline(std::cin, input)) break;

        CommandOutcome outcome;
        if (router.tryHandle(input, ctx, outcome)) {
            ctx.statusMessage = outcome.message;
            continue;
        }

        // Not a command — only meaningful as a move while actively in game.
        if (ctx.state != AppState::InGame || ctx.result != GameResult::ONGOING) {
            if (!input.empty()) {
                ctx.statusMessage = "Not a recognized command. Type /help for a list.";
            }
            continue;
        }
        if (input.empty()) { ctx.statusMessage.clear(); continue; }

        auto matched = parseUserMove(input, legalMoves, ctx.board);
        if (!matched) {
            ctx.statusMessage = "Illegal or unrecognized move: \"" + input + "\".";
            continue;
        }

        std::string san = moveToSAN(ctx.board, *matched, legalMoves);
        Color mover = ctx.board.sideToMove();
        UndoInfo undo;
        ctx.board.makeMove(*matched, undo);
        ctx.history.push_back(HistoryEntry{*matched, san, mover});
        ctx.statusMessage.clear();
    }

    return 0;
}
