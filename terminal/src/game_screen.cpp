// game_screen.cpp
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
#include "game_screen.hpp"
#include "game_actions.hpp"
#include "analysis.hpp"
#include "chess_types.hpp"
#include <cctype>
#include "terminal_ui.hpp"
#include <algorithm>
#include <iostream>

namespace chess {

using input::Key;
using input::KeyPress;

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

bool openPromotionPickerIfNeeded(AppContext& ctx, Square from, Square to,
                                 const std::vector<Move>& legalMoves, bool inAnalysis) {
    std::vector<PieceType> options;
    for (PieceType t : {PieceType::QUEEN, PieceType::ROOK, PieceType::BISHOP, PieceType::KNIGHT}) {
        for (const Move& m : legalMoves) {
            if (m.from == from && m.to == to && m.promotion == t) { options.push_back(t); break; }
        }
    }
    if (options.empty()) return false;
    ctx.promotion.active = true;
    ctx.promotion.inAnalysis = inAnalysis;
    ctx.promotion.from = from;
    ctx.promotion.to = to;
    ctx.promotion.options = std::move(options);
    ctx.promotion.index = 0;
    return true;
}

void handlePromotionKey(AppContext& ctx, const KeyPress& kp,
                        const std::vector<Move>& gameLegalMoves, const std::vector<Move>& analysisLegalMoves) {
    PromotionPicker& pk = ctx.promotion;
    int n = static_cast<int>(pk.options.size());
    if (n == 0) { pk = PromotionPicker{}; return; }

    if (kp.key == Key::Left || kp.key == Key::Up)    { pk.index = (pk.index + n - 1) % n; return; }
    if (kp.key == Key::Right || kp.key == Key::Down) { pk.index = (pk.index + 1) % n; return; }
    // Deliberately no Escape / Ctrl+C: a promotion must be chosen. Taking the move
    // back is Undo's job, and only when the game rules allow it.

    PieceType picked = PieceType::NONE;
    if (kp.key == Key::Enter) {
        picked = pk.options[pk.index];
    } else if (kp.key == Key::Char) {
        char c = static_cast<char>(std::toupper(static_cast<unsigned char>(kp.ch)));
        for (PieceType t : pk.options) if (pieceToChar(t) == c) picked = t;
    }
    if (picked == PieceType::NONE) return;

    const bool inAnalysis = pk.inAnalysis;
    const Square from = pk.from, to = pk.to;
    pk = PromotionPicker{};

    const std::vector<Move>& legalMoves = inAnalysis ? analysisLegalMoves : gameLegalMoves;
    const Move* chosen = nullptr;
    for (const Move& m : legalMoves) {
        if (m.from == from && m.to == to && m.promotion == picked) { chosen = &m; break; }
    }
    if (!chosen) { ctx.selectedSquare.reset(); return; }

    if (inAnalysis) {
        analysisPlayMove(ctx, *chosen, legalMoves);
        return;
    }
    std::string lockReason = boardLockReason(ctx);
    if (!lockReason.empty()) {
        ctx.selectedSquare.reset();
        ctx.statusMessage = lockReason;
        return;
    }
    commitMove(ctx, *chosen, legalMoves);
    ctx.selectedSquare.reset();
}

void handleGameKey(AppContext& ctx, CommandRouter& router, const KeyPress& kp, const std::vector<Move>& legalMoves) {
    bool gameOver = (ctx.result != GameResult::ONGOING);
    bool menuOnly = gameOver || ctx.currentGameMode == GameMode::EvE;
    if (menuOnly) ctx.gameMenu.focused = true;

    if (ctx.gameMenu.focused) {
        std::vector<std::string> labels = gameActionLabels(ctx);
        int itemCount = static_cast<int>(labels.size());
        ctx.gameMenu.list.index = std::clamp(ctx.gameMenu.list.index, 0, itemCount - 1);
        if (kp.key == Key::Up)   { ctx.gameMenu.list.move(-1, itemCount); return; }
        if (kp.key == Key::Down) { ctx.gameMenu.list.move(1, itemCount); return; }
        if ((kp.key == Key::Left || kp.key == Key::Escape) && !menuOnly) { ctx.gameMenu.focused = false; return; }
        if (kp.key != Key::Enter) return;

        const std::string& item = labels[ctx.gameMenu.list.index];
        CommandOutcome outcome;
        std::string menuLock = boardLockReason(ctx);
        if ((item == "Undo" || item == "Redo") && !menuLock.empty() && ctx.currentGameMode != GameMode::PvE) {
            ctx.statusMessage = menuLock;
        } else if (item == "Undo") {
            undoForPlayer(ctx);
            ctx.statusMessage = "Move undone.";
            ctx.gameMenu.list.index = std::min(ctx.gameMenu.list.index, static_cast<int>(gameActionLabels(ctx).size()) - 1);
        } else if (item == "Redo") {
            redoForPlayer(ctx);
            ctx.statusMessage = "Move redone.";
            ctx.gameMenu.list.index = std::min(ctx.gameMenu.list.index, static_cast<int>(gameActionLabels(ctx).size()) - 1);
        } else if (item == "Stop") {
            bool stopped = false;
            for (UciEngine* e : {ctx.gameEngineWhite.get(), ctx.gameEngineBlack.get()}) {
                if (e && e->isSearching()) { e->stopSearch(); stopped = true; }
            }
            ctx.statusMessage = stopped ? "Stopping — the engine will play its best move so far." : "No engine is thinking right now.";
        } else if (item == "Hint") {
            router.tryHandle("/hint", ctx, outcome);
            ctx.statusMessage = outcome.message;
        } else if (item == "Resign") {
            router.tryHandle("/r", ctx, outcome);
            ctx.statusMessage = outcome.message;
        } else if (item == "Draw") {
            router.tryHandle("/d", ctx, outcome);
            ctx.statusMessage = outcome.message;
        } else if (item == "New game") {
            if (ctx.currentGameMode == GameMode::PvP) {
                router.tryHandle("/n", ctx, outcome);
                ctx.statusMessage = outcome.message;
            } else {
                startEngineGame(ctx, router, ctx.currentGameMode);
            }
            ctx.gameMenu.focused = false;
        } else if (item == "Exit") {
            router.tryHandle("/exit", ctx, outcome);
            ctx.statusMessage = outcome.message;
        }
        return;
    }

    if (kp.key == Key::Right && fileOf(ctx.cursorSquare) == 7) { ctx.gameMenu.focused = true; return; }
    if (kp.key == Key::Up || kp.key == Key::Down || kp.key == Key::Left || kp.key == Key::Right) {
        ctx.cursorSquare = moveCursor(ctx.cursorSquare, kp.key, ctx.whiteAtBottom);
        return;
    }
    if (kp.key == Key::Escape) { ctx.selectedSquare.reset(); return; }
    if (kp.key != Key::Enter) return;

    std::string lockReason = boardLockReason(ctx);
    if (!lockReason.empty()) {
        ctx.selectedSquare.reset();
        ctx.statusMessage = lockReason;
        return;
    }

    if (!ctx.selectedSquare.has_value()) {
        Piece p = ctx.board.pieceAt(ctx.cursorSquare);
        if (!p.isEmpty() && p.color == ctx.board.sideToMove()) ctx.selectedSquare = ctx.cursorSquare;
        return;
    }

    Square from = *ctx.selectedSquare;
    if (ctx.cursorSquare == from) { ctx.selectedSquare.reset(); return; }

    if (openPromotionPickerIfNeeded(ctx, from, ctx.cursorSquare, legalMoves, false)) return;

    const Move* chosen = nullptr;
    for (const Move& m : legalMoves) {
        if (m.from == from && m.to == ctx.cursorSquare) { chosen = &m; break; }
    }
    if (chosen) {
        commitMove(ctx, *chosen, legalMoves);
        ctx.selectedSquare.reset();
        return;
    }

    Piece other = ctx.board.pieceAt(ctx.cursorSquare);
    if (!other.isEmpty() && other.color == ctx.board.sideToMove()) ctx.selectedSquare = ctx.cursorSquare;
    else ctx.selectedSquare.reset();
}

void handleEditorCastlingKey(AppContext& ctx, const KeyPress& kp) {
    if (kp.key == Key::Escape) { ctx.editorCastling.active = false; return; }
    if (kp.key == Key::Up)   { ctx.editorCastling.list.move(-1, 5); return; }
    if (kp.key == Key::Down) { ctx.editorCastling.list.move(1, 5); return; }
    if (kp.key != Key::Enter) return;

    Board& b = ctx.editorBoard;
    switch (ctx.editorCastling.list.index) {
        case 0: b.setCastleRightWK(!b.castleRightWK()); break;
        case 1: b.setCastleRightWQ(!b.castleRightWQ()); break;
        case 2: b.setCastleRightBK(!b.castleRightBK()); break;
        case 3: b.setCastleRightBQ(!b.castleRightBQ()); break;
        case 4: ctx.editorCastling.active = false; break;
    }
}

void handleEditorKey(AppContext& ctx, CommandRouter& router, const KeyPress& kp) {
    if (!ctx.editorPalette.focused) {
        if (kp.key == Key::Down && rankOf(ctx.cursorSquare) == 0) { ctx.editorPalette.focused = true; return; }
        if (kp.key == Key::Up || kp.key == Key::Down || kp.key == Key::Left || kp.key == Key::Right) {
            ctx.cursorSquare = moveCursor(ctx.cursorSquare, kp.key, ctx.whiteAtBottom);
            return;
        }
        if (kp.key == Key::Escape) {
            ctx.editorPalette.armedPiece.reset();
            ctx.editorPalette.armedFromBoardSquare.reset();
            ctx.editorPalette.armedFromPaletteCell.reset();
            ctx.editorPalette.trashArmed = false;
            return;
        }
        if (kp.key != Key::Enter) return;

        if (ctx.editorPalette.trashArmed) {
            ctx.editorBoard.setPiece(ctx.cursorSquare, Piece{});
            return;
        }

        if (!ctx.editorPalette.armedPiece.has_value()) {
            Piece existing = ctx.editorBoard.pieceAt(ctx.cursorSquare);
            if (!existing.isEmpty()) {
                ctx.editorPalette.armedPiece = existing;
                ctx.editorPalette.armedFromBoardSquare = ctx.cursorSquare;
                ctx.editorPalette.armedFromPaletteCell.reset();
            }
            return;
        }

        Square source = ctx.editorPalette.armedFromBoardSquare.value_or(NO_SQUARE);
        if (ctx.cursorSquare == source) {
            ctx.editorPalette.armedPiece.reset();
            ctx.editorPalette.armedFromBoardSquare.reset();
            return;
        }

        Piece p = *ctx.editorPalette.armedPiece;
        if (p.type == PieceType::KING) {
            Square existingKing = ctx.editorBoard.kingSquare(p.color);
            if (existingKing != NO_SQUARE && existingKing != ctx.cursorSquare && existingKing != source) {
                ctx.statusMessage = "Only one king per color.";
                return;
            }
        }
        if (p.type == PieceType::PAWN && (rankOf(ctx.cursorSquare) == 0 || rankOf(ctx.cursorSquare) == 7)) {
            ctx.statusMessage = "Pawns can't be placed on the back rank.";
            return;
        }

        ctx.editorBoard.setPiece(ctx.cursorSquare, p);
        if (ctx.editorPalette.armedFromBoardSquare.has_value()) {
            ctx.editorBoard.setPiece(*ctx.editorPalette.armedFromBoardSquare, Piece{});
            ctx.editorPalette.armedPiece.reset();
            ctx.editorPalette.armedFromBoardSquare.reset();
        }

        ctx.statusMessage.clear();
        return;
    }

    static const int rowWidth[3] = {6, 6, 7};
    if (kp.key == Key::Up) {
        if (ctx.editorPalette.row == 0) { ctx.editorPalette.focused = false; return; }
        ctx.editorPalette.row--;
        ctx.editorPalette.col = std::min(ctx.editorPalette.col, rowWidth[ctx.editorPalette.row] - 1);
        return;
    }
    if (kp.key == Key::Down) {
        ctx.editorPalette.row = std::min(ctx.editorPalette.row + 1, 2);
        ctx.editorPalette.col = std::min(ctx.editorPalette.col, rowWidth[ctx.editorPalette.row] - 1);
        return;
    }
    if (kp.key == Key::Left || kp.key == Key::Right) {
        int w = rowWidth[ctx.editorPalette.row];
        ctx.editorPalette.col = (kp.key == Key::Right) ? (ctx.editorPalette.col + 1) % w : (ctx.editorPalette.col + w - 1) % w;
        return;
    }
    if (kp.key == Key::Escape) { ctx.editorPalette.focused = false; return; }
    if (kp.key != Key::Enter) return;

    int row = ctx.editorPalette.row, col = ctx.editorPalette.col;
    if (row == 0 || row == 1) {
        static const PieceType typesByCol[6] = {
            PieceType::KING, PieceType::QUEEN, PieceType::ROOK, PieceType::BISHOP, PieceType::KNIGHT, PieceType::PAWN
        };
        Color color = (row == 0) ? Color::WHITE : Color::BLACK;
        bool sameCell = ctx.editorPalette.armedPiece.has_value() && !ctx.editorPalette.armedFromBoardSquare.has_value()
                        && ctx.editorPalette.armedFromPaletteCell.has_value()
                        && *ctx.editorPalette.armedFromPaletteCell == std::make_pair(row, col);
        if (sameCell) {
            ctx.editorPalette.armedPiece.reset();
            ctx.editorPalette.armedFromPaletteCell.reset();
            return;
        }
        ctx.editorPalette.armedPiece = Piece{typesByCol[col], color};
        ctx.editorPalette.armedFromBoardSquare.reset();
        ctx.editorPalette.armedFromPaletteCell = std::make_pair(row, col);
        ctx.editorPalette.trashArmed = false;
        return;
    }

    CommandOutcome outcome;
    switch (col) {
        case 0:
            if (ctx.editorPalette.trashArmed) {
                ctx.editorPalette.trashArmed = false;
                break;
            }
            ctx.editorPalette.trashArmed = true;
            ctx.editorPalette.armedPiece.reset();
            ctx.editorPalette.armedFromBoardSquare.reset();
            ctx.editorPalette.armedFromPaletteCell.reset();
            break;
        case 1:
            ctx.confirm.purpose = ConfirmPurpose::ClearBoard;
            ctx.confirm.prompt = "Clear the entire board?";
            ctx.confirm.index = 0;
            break;
        case 2:
            ctx.confirm.purpose = ConfirmPurpose::ResetBoard;
            ctx.confirm.prompt = "Reset to the standard starting position?";
            ctx.confirm.index = 0;
            break;
        case 3: {
            ui::BoardHighlights noHighlights;
            ui::renderFrame(ctx, ctx.editorBoard, noHighlights);
            std::cout << " Paste FEN: " << std::flush;
            input::LineInput line = input::readLine();
            if (!line.cancelled && !line.text.empty()) {
                if (router.tryHandle("/ifen " + line.text, ctx, outcome)) ctx.statusMessage = outcome.message;
            }
            break;
        }
        case 4:
            ctx.state = AppState::MainMenu;
            ctx.menu.subScreen = MenuSubScreen::ModeSelect;
            ctx.editorPalette = EditorPalette{};
            ctx.statusMessage = "Position saved. Press Play when ready.";
            break;
        case 5:
            ctx.editorCastling.active = true;
            ctx.editorCastling.list.index = 0;
            break;
        case 6:
            router.tryHandle("/exit", ctx, outcome);
            ctx.statusMessage = outcome.message;
            ctx.editorPalette = EditorPalette{};
            break;
    }
}

}
