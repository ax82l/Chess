// main.cpp
// Chess by ax82l
//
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

} // namespace

int main() {
    AppContext ctx;
    ctx.statusMessage = "Welcome! Type /n to start a new game, or /help for a list of commands.";
    CommandRouter router;

    {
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
        } else if (ctx.state == AppState::InEditor) {
            // Editor gets the same last-move and check highlighting as a
            // live game, computed from its own separate move history.
            if (!ctx.editorHistory.empty()) {
                highlights.lastMoveFrom = ctx.editorHistory.back().move.from;
                highlights.lastMoveTo = ctx.editorHistory.back().move.to;
            }
            if (ctx.editorBoard.isInCheck(ctx.editorBoard.sideToMove())) {
                highlights.checkSquare = ctx.editorBoard.kingSquare(ctx.editorBoard.sideToMove());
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
    } // ScreenGuard destructs here, restoring the normal terminal screen

    if (ctx.quitRequested) std::cout << "Goodbye!\n";
    return 0;
}
