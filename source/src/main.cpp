// main.cpp
// Chess by ax82l
//
// v0.2.0: raw-terminal key input (arrow-key menu and board navigation,
// 't' opens a slash-command/SAN line), nested main menu, an in-game piece
// cursor, y/n draw offers, and the expanded /theme command.
#include <algorithm>
#include <iostream>
#include <string>
#include "app_context.hpp"
#include "command.hpp"
#include "notation.hpp"
#include "terminal_input.hpp"
#include "terminal_ui.hpp"

using namespace chess;
using chess::input::Key;
using chess::input::KeyPress;

namespace {

struct ScreenGuard {
    ScreenGuard() { ui::initScreen(); }
    ~ScreenGuard() { ui::shutdownScreen(); }
};

// Applies a fully-legal Move to `board`, recording it in `history` with its
// SAN. Shared by typed-move input and the arrow-key piece cursor so both
// paths stay in perfect sync.
void commitMove(Board& board, std::vector<HistoryEntry>& history, const Move& move,
                 const std::vector<Move>& legalMoves) {
    std::string san = moveToSAN(board, move, legalMoves);
    Color mover = board.sideToMove();
    UndoInfo undo;
    board.makeMove(move, undo);
    history.push_back(HistoryEntry{move, san, mover});
}

// Moves the in-game cursor one square in a screen-relative direction,
// accounting for board orientation (whiteAtBottom / flipped).
Square moveCursor(Square cur, Key dir, bool whiteAtBottom) {
    int file = fileOf(cur), rank = rankOf(cur);
    switch (dir) {
        case Key::Up:    rank += whiteAtBottom ? 1 : -1; break;
        case Key::Down:  rank += whiteAtBottom ? -1 : 1; break;
        case Key::Left:  file += whiteAtBottom ? -1 : 1; break;
        case Key::Right: file += whiteAtBottom ? 1 : -1; break;
        default: break;
    }
    file = std::clamp(file, 0, 7);
    rank = std::clamp(rank, 0, 7);
    return makeSquare(file, rank);
}

std::string autoStatusLine(const AppContext& ctx, const Board& board, bool inCheck) {
    if (ctx.state != AppState::InGame) return "";
    if (ctx.result != GameResult::ONGOING) {
        std::string line;
        switch (ctx.result) {
            case GameResult::WHITE_WINS: line = "White wins"; break;
            case GameResult::BLACK_WINS: line = "Black wins"; break;
            case GameResult::DRAW: line = "Draw"; break;
            default: break;
        }
        if (!ctx.resultReason.empty()) line += " (" + ctx.resultReason + ")";
        return line;
    }
    std::string side = (board.sideToMove() == Color::WHITE) ? "White" : "Black";
    return inCheck ? ("Check, " + side + " to move") : (side + " to move");
}

// Handles one keypress while ctx.state == MainMenu (root list or the
// New Game mode-select sub-screen).
void handleMenuKey(AppContext& ctx, CommandRouter& router, const KeyPress& kp) {
    CommandOutcome outcome;

    if (!ctx.menu.inModeSelect) {
        static constexpr MainMenuItem kItems[] = {
            MainMenuItem::NewGame, MainMenuItem::Analysis, MainMenuItem::Theme,
            MainMenuItem::Settings, MainMenuItem::Help, MainMenuItem::About, MainMenuItem::Exit
        };
        constexpr int n = 7;
        int idx = 0;
        for (int i = 0; i < n; i++) if (kItems[i] == ctx.menu.rootSelection) idx = i;

        if (kp.key == Key::Up)   { idx = (idx - 1 + n) % n; ctx.menu.rootSelection = kItems[idx]; return; }
        if (kp.key == Key::Down) { idx = (idx + 1) % n; ctx.menu.rootSelection = kItems[idx]; return; }
        if (kp.key != Key::Enter) return;

        switch (ctx.menu.rootSelection) {
            case MainMenuItem::NewGame:
                ctx.menu.inModeSelect = true;
                ctx.menu.modeSelection = GameMode::PvP;
                ctx.menu.bottomBarIndex = -1;
                return;
            case MainMenuItem::Analysis:
                router.tryHandle("/a", ctx, outcome);
                ctx.statusMessage = outcome.message;
                return;
            case MainMenuItem::Theme:
                ctx.statusMessage = "Press T then /theme s|p ... to customize colors and piece shape.";
                return;
            case MainMenuItem::Settings:
                router.tryHandle("/s", ctx, outcome);
                ctx.statusMessage = outcome.message;
                return;
            case MainMenuItem::Help:
                router.tryHandle("/help", ctx, outcome);
                ctx.statusMessage = outcome.message;
                return;
            case MainMenuItem::About:
                ctx.statusMessage = "Chess by ax82l.";
                return;
            case MainMenuItem::Exit:
                router.tryHandle("/exit", ctx, outcome);
                ctx.statusMessage = outcome.message;
                return;
        }
        return;
    }

    // Mode-select sub-screen
    if (kp.key == Key::Escape) { ctx.menu.inModeSelect = false; return; }

    if (ctx.menu.bottomBarIndex < 0) {
        // Focus on the PvP / PvE / EvE row
        if (kp.key == Key::Left || kp.key == Key::Right) {
            int m = static_cast<int>(ctx.menu.modeSelection);
            m = (kp.key == Key::Right) ? (m + 1) % 3 : (m + 2) % 3;
            ctx.menu.modeSelection = static_cast<GameMode>(m);
            return;
        }
        if (kp.key == Key::Down) { ctx.menu.bottomBarIndex = 0; return; }
        if (kp.key == Key::Enter) {
            if (ctx.menu.modeSelection == GameMode::PvP) {
                router.tryHandle("/n", ctx, outcome);
                ctx.statusMessage = outcome.message;
                ctx.menu.inModeSelect = false;
            } else {
                ctx.statusMessage = "Engine import isn't implemented yet. Try PvP for now.";
            }
        }
        return;
    }

    // Focus on the contextual bottom bar
    std::vector<std::string> items = {"Game rules", "Edit board", "Flip board"};
    if (ctx.menu.modeSelection == GameMode::PvE) items.push_back("Choose engine");
    if (ctx.menu.modeSelection == GameMode::EvE) { items.push_back("White engine"); items.push_back("Black engine"); }

    if (kp.key == Key::Up) { ctx.menu.bottomBarIndex = -1; return; }
    if (kp.key == Key::Left || kp.key == Key::Right) {
        int n = static_cast<int>(items.size());
        ctx.menu.bottomBarIndex = (kp.key == Key::Right)
            ? (ctx.menu.bottomBarIndex + 1) % n
            : (ctx.menu.bottomBarIndex + n - 1) % n;
        return;
    }
    if (kp.key == Key::Enter) {
        const std::string& item = items[ctx.menu.bottomBarIndex];
        if (item == "Game rules") {
            ctx.rules.showLegalMoves = !ctx.rules.showLegalMoves;
            ctx.statusMessage = std::string("showlegalmoves: ") + (ctx.rules.showLegalMoves ? "on" : "off");
        } else if (item == "Edit board") {
            ctx.editorBoard.setStartPosition();
            ctx.state = AppState::InEditor;
            ctx.menu.inModeSelect = false;
            ctx.statusMessage = "Editor opened with the standard starting position.";
        } else if (item == "Flip board") {
            ctx.whiteAtBottom = !ctx.whiteAtBottom;
        } else {
            ctx.statusMessage = "No engines imported yet.";
        }
    }
}

// Handles one keypress while ctx.state == InGame: moves the piece cursor,
// or (with a piece already picked up) commits a move.
void handleGameKey(AppContext& ctx, const KeyPress& kp, const std::vector<Move>& legalMoves) {
    if (kp.key == Key::Up || kp.key == Key::Down || kp.key == Key::Left || kp.key == Key::Right) {
        ctx.cursorSquare = moveCursor(ctx.cursorSquare, kp.key, ctx.whiteAtBottom);
        return;
    }
    if (kp.key == Key::Escape) { ctx.selectedSquare.reset(); return; }
    if (kp.key != Key::Enter) return;

    if (!ctx.selectedSquare.has_value()) {
        Piece p = ctx.board.pieceAt(ctx.cursorSquare);
        if (!p.isEmpty() && p.color == ctx.board.sideToMove()) {
            ctx.selectedSquare = ctx.cursorSquare;
        }
        return;
    }

    Square from = *ctx.selectedSquare;
    if (ctx.cursorSquare == from) { ctx.selectedSquare.reset(); return; }

    const Move* chosen = nullptr;
    for (const Move& m : legalMoves) {
        if (m.from == from && m.to == ctx.cursorSquare) {
            if (!chosen || m.promotion == PieceType::QUEEN) chosen = &m; // default to queen promotion
        }
    }
    if (chosen) {
        commitMove(ctx.board, ctx.history, *chosen, legalMoves);
        ctx.selectedSquare.reset();
        return;
    }

    Piece other = ctx.board.pieceAt(ctx.cursorSquare);
    if (!other.isEmpty() && other.color == ctx.board.sideToMove()) {
        ctx.selectedSquare = ctx.cursorSquare;
    } else {
        ctx.selectedSquare.reset();
    }
}

} // namespace

int main() {
    AppContext ctx;
    CommandRouter router;

    {
    ScreenGuard screenGuard;
    input::RawModeGuard rawGuard;

    while (!ctx.quitRequested) {
        std::vector<Move> legalMoves;
        Board& activeBoard = (ctx.state == AppState::InEditor) ? ctx.editorBoard
                            : (ctx.state == AppState::InAnalysis) ? ctx.analysisBoard
                            : ctx.board;
        ui::BoardHighlights highlights;
        bool inCheck = false;

        if (ctx.state == AppState::InGame && ctx.result == GameResult::ONGOING) {
            legalMoves = ctx.board.generateLegalMoves();
            annotateCheckFlags(ctx.board, legalMoves);

            if (!ctx.history.empty()) {
                highlights.lastMoveFrom = ctx.history.back().move.from;
                highlights.lastMoveTo = ctx.history.back().move.to;
            }
            inCheck = ctx.board.isInCheck(ctx.board.sideToMove());
            if (inCheck) highlights.checkSquare = ctx.board.kingSquare(ctx.board.sideToMove());

            if (ctx.selectedSquare.has_value()) {
                for (const Move& m : legalMoves) if (m.from == *ctx.selectedSquare) highlights.legalDestinations.push_back(m.to);
            } else if (ctx.rules.showLegalMoves) {
                for (const Move& m : legalMoves) highlights.legalDestinations.push_back(m.to);
            }
            highlights.cursorSquare = ctx.cursorSquare;
            highlights.selectedSquare = ctx.selectedSquare;

            if (legalMoves.empty()) {
                if (inCheck) {
                    ctx.result = (ctx.board.sideToMove() == Color::WHITE) ? GameResult::BLACK_WINS : GameResult::WHITE_WINS;
                    ctx.resultReason = "checkmate";
                } else {
                    ctx.result = GameResult::DRAW;
                    ctx.resultReason = "stalemate";
                }
            }
        } else if (ctx.state == AppState::InEditor) {
            // static preview, no highlights needed beyond nothing
        } else if (ctx.state == AppState::InAnalysis) {
            if (!ctx.analysisHistory.empty()) {
                highlights.lastMoveFrom = ctx.analysisHistory.back().move.from;
                highlights.lastMoveTo = ctx.analysisHistory.back().move.to;
            }
            if (ctx.analysisBoard.isInCheck(ctx.analysisBoard.sideToMove())) {
                highlights.checkSquare = ctx.analysisBoard.kingSquare(ctx.analysisBoard.sideToMove());
            }
        }

        std::string savedStatus = ctx.statusMessage;
        if (savedStatus.empty()) savedStatus = autoStatusLine(ctx, ctx.board, inCheck);
        ctx.statusMessage = savedStatus;
        ui::renderFrame(ctx, activeBoard, highlights);
        ctx.statusMessage.clear();

        KeyPress kp = input::readKey();
        if (kp.key == Key::None) { ctx.quitRequested = true; break; } // EOF (piped input / closed terminal)

        // --- Pending draw offer intercepts everything except y/n ---
        if (ctx.drawOfferPending) {
            if (kp.key == Key::Char && (kp.ch == 'y' || kp.ch == 'Y')) {
                ctx.result = GameResult::DRAW;
                ctx.resultReason = "agreement";
                ctx.drawOfferPending = false;
            } else if (kp.key == Key::Char && (kp.ch == 'n' || kp.ch == 'N')) {
                ctx.drawOfferPending = false;
                ctx.statusMessage = "Draw declined.";
            }
            continue;
        }

        if (kp.key == Key::OpenCommandLine) {
            std::cout << "\n> " << std::flush;
            std::string typed = input::readCommandLine();

            CommandOutcome outcome;
            if (router.tryHandle(typed, ctx, outcome)) {
                ctx.statusMessage = outcome.message;
                continue;
            }
            // Not a command: only meaningful as a SAN/coordinate move in InGame.
            if (ctx.state == AppState::InGame && ctx.result == GameResult::ONGOING && !typed.empty()) {
                auto matched = parseUserMove(typed, legalMoves, ctx.board);
                if (matched) {
                    commitMove(ctx.board, ctx.history, *matched, legalMoves);
                    ctx.selectedSquare.reset();
                } else {
                    ctx.statusMessage = "Illegal move";
                }
            }
            continue;
        }

        if (kp.key == Key::CtrlC) {
            if (ctx.selectedSquare.has_value()) ctx.selectedSquare.reset();
            else if (ctx.menu.inModeSelect) ctx.menu.inModeSelect = false;
            continue;
        }

        if (ctx.state == AppState::MainMenu && !ctx.settingsOpen) {
            handleMenuKey(ctx, router, kp);
            continue;
        }

        if (ctx.settingsOpen) {
            // Settings overlay currently has no dedicated key navigation of
            // its own yet — press T to run /theme, /s-adjacent commands, or
            // /exit to close it.
            continue;
        }

        if (ctx.state == AppState::InGame && ctx.result == GameResult::ONGOING) {
            handleGameKey(ctx, kp, legalMoves);
            continue;
        }

        // InEditor / InAnalysis / finished InGame: arrows currently do
        // nothing beyond board navigation once editor/analysis cursors are
        // added in a future version. Press T for commands.
    }
    } // ScreenGuard/RawModeGuard destruct here, restoring the normal terminal

    if (ctx.quitRequested) std::cout << "\nGoodbye!\n";
    return 0;
}
