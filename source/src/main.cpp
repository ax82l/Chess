// main.cpp
// Chess by ax82l
//
// v0.2.1: the cursor now reaches almost everything commands could already
// do — a live Theme preview, a real (if mostly placeholder) Settings
// screen, a Game Rules toggle screen, scrollable Help/About pages, a full
// piece-placement Editor, and an in-game Resign/Draw/New game panel — with
// slash commands kept as the fast path once you know the app. The command
// line (T) now stays open across multiple lines until Escape closes it.
#include <algorithm>
#include <iostream>
#include <string>
#include "app_context.hpp"
#include "command.hpp"
#include "content_text.hpp"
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

void commitMove(Board& board, std::vector<HistoryEntry>& history, const Move& move,
                 const std::vector<Move>& legalMoves) {
    std::string san = moveToSAN(board, move, legalMoves);
    Color mover = board.sideToMove();
    UndoInfo undo;
    board.makeMove(move, undo);
    history.push_back(HistoryEntry{move, san, mover});
}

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

// Runs one typed line (command or SAN move) through the router, falling
// back to move parsing. Used by both the chat overlay and the editor's
// Import FEN box.
std::string processTypedLine(AppContext& ctx, CommandRouter& router, const std::vector<Move>& legalMoves,
                              const std::string& typed) {
    CommandOutcome outcome;
    if (router.tryHandle(typed, ctx, outcome)) return outcome.message;
    if (ctx.state == AppState::InGame && ctx.result == GameResult::ONGOING && !typed.empty()) {
        auto matched = parseUserMove(typed, legalMoves, ctx.board);
        if (matched) {
            commitMove(ctx.board, ctx.history, *matched, legalMoves);
            ctx.selectedSquare.reset();
            return "";
        }
        return "Illegal move";
    }
    return "";
}

// The command line (T): stays open, echoing a running log, until Escape.
void runChat(AppContext& ctx, CommandRouter& router, const std::vector<Move>& legalMoves) {
    ctx.chat.open = true;
    while (ctx.chat.open) {
        Board dummy;
        ui::BoardHighlights noHighlights;
        ui::renderFrame(ctx, dummy, noHighlights);

        input::LineInput line = input::readLine();
        if (line.cancelled) { ctx.chat.open = false; break; }
        if (line.text.empty()) continue;

        ctx.chat.push("> " + line.text);
        std::string result = processTypedLine(ctx, router, legalMoves, line.text);
        if (!result.empty()) ctx.chat.push(result);
    }
}

// --- Main menu: root list ---
void handleMenuRootKey(AppContext& ctx, CommandRouter& router, const KeyPress& kp) {
    static constexpr MainMenuItem kItems[] = {
        MainMenuItem::NewGame, MainMenuItem::Analysis, MainMenuItem::Theme,
        MainMenuItem::Settings, MainMenuItem::Help, MainMenuItem::About, MainMenuItem::Exit
    };
    constexpr int n = 7;
    int idx = 0;
    for (int i = 0; i < n; i++) if (kItems[i] == ctx.menu.rootSelection) idx = i;

    if (kp.key == Key::Up)   { ctx.menu.rootSelection = kItems[(idx - 1 + n) % n]; return; }
    if (kp.key == Key::Down) { ctx.menu.rootSelection = kItems[(idx + 1) % n]; return; }
    if (kp.key != Key::Enter) return;

    CommandOutcome outcome;
    switch (ctx.menu.rootSelection) {
        case MainMenuItem::NewGame:
            ctx.menu.subScreen = MenuSubScreen::ModeSelect;
            ctx.menu.modeSelection = GameMode::PvP;
            ctx.menu.modeBarIndex = -1;
            break;
        case MainMenuItem::Analysis:
            router.tryHandle("/a", ctx, outcome);
            ctx.statusMessage = outcome.message;
            break;
        case MainMenuItem::Theme:
            ctx.menu.subScreen = MenuSubScreen::Theme;
            ctx.menu.themeList.index = 0;
            ctx.menu.themeEditingField = false;
            break;
        case MainMenuItem::Settings:
            ctx.menu.subScreen = MenuSubScreen::Settings;
            ctx.menu.settingsList.index = 0;
            break;
        case MainMenuItem::Help:
            ctx.menu.subScreen = MenuSubScreen::Help;
            ctx.menu.textAtExit = false;
            ctx.menu.textScrollTop = 0;
            break;
        case MainMenuItem::About:
            ctx.menu.subScreen = MenuSubScreen::About;
            ctx.menu.textAtExit = false;
            ctx.menu.textScrollTop = 0;
            break;
        case MainMenuItem::Exit:
            router.tryHandle("/exit", ctx, outcome);
            ctx.statusMessage = outcome.message;
            break;
    }
}

// --- Main menu: New Game mode-select sub-screen ---
void handleModeSelectKey(AppContext& ctx, CommandRouter& router, const KeyPress& kp) {
    if (kp.key == Key::Escape) { ctx.menu.subScreen = MenuSubScreen::None; return; }
    CommandOutcome outcome;

    if (ctx.menu.modeBarIndex < 0) {
        if (kp.key == Key::Left || kp.key == Key::Right) {
            int m = static_cast<int>(ctx.menu.modeSelection);
            m = (kp.key == Key::Right) ? (m + 1) % 3 : (m + 2) % 3;
            ctx.menu.modeSelection = static_cast<GameMode>(m);
            return;
        }
        if (kp.key == Key::Down) { ctx.menu.modeBarIndex = 0; return; }
        if (kp.key == Key::Enter) {
            if (ctx.menu.modeSelection == GameMode::PvP) {
                router.tryHandle("/n", ctx, outcome);
                ctx.currentGameMode = GameMode::PvP;
                ctx.statusMessage = outcome.message;
                ctx.menu.subScreen = MenuSubScreen::None;
            } else {
                ctx.statusMessage = "Engine import isn't implemented yet. Try PvP for now.";
            }
        }
        return;
    }

    std::vector<std::string> items = {"Game rules", "Edit board"};
    if (ctx.menu.modeSelection == GameMode::PvP) items.push_back("Flip board");
    if (ctx.menu.modeSelection == GameMode::PvE) items.push_back("Choose engine");
    if (ctx.menu.modeSelection == GameMode::EvE) { items.push_back("White engine"); items.push_back("Black engine"); }
    items.push_back("Exit");

    if (kp.key == Key::Up) { ctx.menu.modeBarIndex = -1; return; }
    if (kp.key == Key::Left || kp.key == Key::Right) {
        int n = static_cast<int>(items.size());
        ctx.menu.modeBarIndex = (kp.key == Key::Right) ? (ctx.menu.modeBarIndex + 1) % n : (ctx.menu.modeBarIndex + n - 1) % n;
        return;
    }
    if (kp.key != Key::Enter) return;

    const std::string& item = items[ctx.menu.modeBarIndex];
    if (item == "Game rules") {
        ctx.menu.subScreen = MenuSubScreen::GameRules;
        ctx.menu.gameRulesList.index = 0;
    } else if (item == "Edit board") {
        ctx.editorBoard.setStartPosition();
        ctx.whiteAtBottom = true;
        ctx.editorPalette = EditorPalette{};
        ctx.state = AppState::InEditor;
        ctx.menu.subScreen = MenuSubScreen::None;
        ctx.statusMessage = "Editor opened with the standard starting position.";
    } else if (item == "Flip board") {
        ctx.autoFlipForMover = !ctx.autoFlipForMover;
        ctx.statusMessage = std::string("Flip board: ") + (ctx.autoFlipForMover ? "on" : "off");
    } else if (item == "Exit") {
        ctx.menu.subScreen = MenuSubScreen::None;
    } else {
        ctx.statusMessage = "No engines imported yet.";
    }
}

// --- Theme screen ---
void handleThemeKey(AppContext& ctx, const KeyPress& kp) {
    if (kp.key == Key::Escape) { ctx.menu.subScreen = MenuSubScreen::None; return; }
    if (kp.key == Key::Up)   { ctx.menu.themeList.move(-1, 6); return; }
    if (kp.key == Key::Down) { ctx.menu.themeList.move(1, 6); return; }
    if (kp.key != Key::Enter) return;

    ui::Theme& theme = ctx.settings.theme;
    switch (ctx.menu.themeList.index) {
        case 4: { // shape cycle
            theme.pieceShape = (theme.pieceShape == ui::PieceShape::Normal) ? ui::PieceShape::Letter
                              : (theme.pieceShape == ui::PieceShape::Letter) ? ui::PieceShape::Blindfold
                              : ui::PieceShape::Normal;
            return;
        }
        case 5: ctx.menu.subScreen = MenuSubScreen::None; return; // Exit
        default: break; // 0-3 handled by the caller (needs blocking text input)
    }
}

// Handles Enter on a Theme color field (indices 0-3): prompts and reads a
// hex value inline, then applies it (with the same boundary/validation
// rules the /theme command uses).
void handleThemeFieldEdit(AppContext& ctx) {
    static const char* fieldNames[] = {"Square (light)", "Square (dark)", "Piece (white)", "Piece (black)"};
    int idx = ctx.menu.themeList.index;
    if (idx < 0 || idx > 3) return;

    ctx.menu.themeEditingField = true;
    ui::BoardHighlights noHighlights; Board dummy;
    ui::renderFrame(ctx, dummy, noHighlights);
    std::cout << " " << fieldNames[idx] << " hex: " << std::flush;

    input::LineInput line = input::readLine();
    ctx.menu.themeEditingField = false;
    if (line.cancelled || line.text.empty()) return;
    if (!ui::isValidHex(line.text)) { ctx.statusMessage = "Not a valid hex color."; return; }

    ui::RGB value = ui::hexToRgb(line.text);
    ui::Theme& theme = ctx.settings.theme;
    switch (idx) {
        case 0: theme.lightSquare = value; ctx.statusMessage = "Square (light) updated."; break;
        case 1: theme.darkSquare = value; ctx.statusMessage = "Square (dark) updated."; break;
        case 2: {
            double threshold = ui::rgbToHsl(theme.pieceBoundary).l;
            bool adjusted = ui::rgbToHsl(value).l <= threshold;
            theme.whitePiecePreference = value;
            ctx.statusMessage = adjusted ? "Piece (white) updated (lightened to stay on its side of the boundary)."
                                          : "Piece (white) updated.";
            break;
        }
        case 3: {
            double threshold = ui::rgbToHsl(theme.pieceBoundary).l;
            bool adjusted = ui::rgbToHsl(value).l >= threshold;
            theme.blackPiecePreference = value;
            ctx.statusMessage = adjusted ? "Piece (black) updated (darkened to stay on its side of the boundary)."
                                          : "Piece (black) updated.";
            break;
        }
    }
}

// --- Settings screen (placeholder) ---
void handleSettingsKey(AppContext& ctx, const KeyPress& kp) {
    if (kp.key == Key::Escape) { ctx.menu.subScreen = MenuSubScreen::None; return; }
    if (kp.key == Key::Up)   { ctx.menu.settingsList.move(-1, 2); return; }
    if (kp.key == Key::Down) { ctx.menu.settingsList.move(1, 2); return; }
    if (kp.key != Key::Enter) return;
    if (ctx.menu.settingsList.index == 1) ctx.menu.subScreen = MenuSubScreen::None;
    else ctx.statusMessage = "Nothing to configure yet.";
}

// --- Game Rules screen ---
void handleGameRulesKey(AppContext& ctx, const KeyPress& kp) {
    if (kp.key == Key::Escape) { ctx.menu.subScreen = MenuSubScreen::ModeSelect; return; }
    if (kp.key == Key::Up)   { ctx.menu.gameRulesList.move(-1, 2); return; }
    if (kp.key == Key::Down) { ctx.menu.gameRulesList.move(1, 2); return; }
    if (kp.key != Key::Enter) return;
    if (ctx.menu.gameRulesList.index == 0) {
        ctx.rules.showLegalMoves = !ctx.rules.showLegalMoves;
    } else {
        ctx.menu.subScreen = MenuSubScreen::ModeSelect;
    }
}

// --- Help / About: shared scrollable-text handler ---
void handleTextPageKey(AppContext& ctx, const KeyPress& kp, size_t lineCount) {
    constexpr int viewport = 14;
    int maxScroll = std::max(0, static_cast<int>(lineCount) - viewport);

    if (kp.key == Key::Escape) {
        ctx.menu.subScreen = MenuSubScreen::None;
        return;
    }
    if (ctx.menu.textAtExit) {
        if (kp.key == Key::Down) ctx.menu.textAtExit = false;
        else if (kp.key == Key::Enter) ctx.menu.subScreen = MenuSubScreen::None;
        return;
    }
    if (kp.key == Key::Up) {
        if (ctx.menu.textScrollTop <= 0) ctx.menu.textAtExit = true;
        else ctx.menu.textScrollTop--;
    } else if (kp.key == Key::Down) {
        ctx.menu.textScrollTop = std::min(ctx.menu.textScrollTop + 1, maxScroll);
    }
}

// --- Confirm dialog (Yes/No) ---
void handleConfirmKey(AppContext& ctx, const KeyPress& kp) {
    bool resolve = false, yes = false;
    if (kp.key == Key::Up || kp.key == Key::Down || kp.key == Key::Left || kp.key == Key::Right) {
        ctx.confirm.index = 1 - ctx.confirm.index;
        return;
    }
    if (kp.key == Key::Enter) { resolve = true; yes = (ctx.confirm.index == 0); }
    else if (kp.key == Key::Char && (kp.ch == 'y' || kp.ch == 'Y')) { resolve = true; yes = true; }
    else if (kp.key == Key::Char && (kp.ch == 'n' || kp.ch == 'N')) { resolve = true; yes = false; }
    else if (kp.key == Key::Escape) { resolve = true; yes = false; }
    if (!resolve) return;

    ConfirmPurpose purpose = ctx.confirm.purpose;
    ctx.confirm = ConfirmDialog{};
    if (purpose == ConfirmPurpose::DrawOffer) {
        if (yes) { ctx.result = GameResult::DRAW; ctx.resultReason = "agreement"; }
        else ctx.statusMessage = "Draw declined.";
    } else if (purpose == ConfirmPurpose::ClearBoard) {
        if (yes) ctx.editorBoard.loadFEN("8/8/8/8/8/8/8/8 w - - 0 1");
    }
}

// --- In-game: piece cursor and the Resign/Draw/New game panel ---
void handleGameKey(AppContext& ctx, CommandRouter& router, const KeyPress& kp, const std::vector<Move>& legalMoves) {
    if (ctx.gameMenu.focused) {
        if (kp.key == Key::Up)   { ctx.gameMenu.list.move(-1, 3); return; }
        if (kp.key == Key::Down) { ctx.gameMenu.list.move(1, 3); return; }
        if (kp.key == Key::Left || kp.key == Key::Escape) { ctx.gameMenu.focused = false; return; }
        if (kp.key != Key::Enter) return;

        CommandOutcome outcome;
        if (ctx.gameMenu.list.index == 0) { // Resign
            router.tryHandle("/r", ctx, outcome);
            ctx.statusMessage = outcome.message;
        } else if (ctx.gameMenu.list.index == 1) { // Draw
            router.tryHandle("/d", ctx, outcome);
            ctx.statusMessage = outcome.message;
        } else { // New game
            router.tryHandle("/n", ctx, outcome);
            ctx.statusMessage = outcome.message;
            ctx.gameMenu.focused = false;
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

    if (!ctx.selectedSquare.has_value()) {
        Piece p = ctx.board.pieceAt(ctx.cursorSquare);
        if (!p.isEmpty() && p.color == ctx.board.sideToMove()) ctx.selectedSquare = ctx.cursorSquare;
        return;
    }

    Square from = *ctx.selectedSquare;
    if (ctx.cursorSquare == from) { ctx.selectedSquare.reset(); return; }

    const Move* chosen = nullptr;
    for (const Move& m : legalMoves) {
        if (m.from == from && m.to == ctx.cursorSquare) {
            if (!chosen || m.promotion == PieceType::QUEEN) chosen = &m;
        }
    }
    if (chosen) {
        commitMove(ctx.board, ctx.history, *chosen, legalMoves);
        ctx.selectedSquare.reset();
        return;
    }

    Piece other = ctx.board.pieceAt(ctx.cursorSquare);
    if (!other.isEmpty() && other.color == ctx.board.sideToMove()) ctx.selectedSquare = ctx.cursorSquare;
    else ctx.selectedSquare.reset();
}

// --- Editor: board cursor + piece palette ---
void handleEditorKey(AppContext& ctx, CommandRouter& router, const KeyPress& kp) {
    if (!ctx.editorPalette.focused) {
        if (kp.key == Key::Down && rankOf(ctx.cursorSquare) == 0) { ctx.editorPalette.focused = true; return; }
        if (kp.key == Key::Up || kp.key == Key::Down || kp.key == Key::Left || kp.key == Key::Right) {
            ctx.cursorSquare = moveCursor(ctx.cursorSquare, kp.key, ctx.whiteAtBottom);
            return;
        }
        if (kp.key == Key::Escape) {
            ctx.editorPalette.armedPiece.reset();
            ctx.editorPalette.trashArmed = false;
            return;
        }
        if (kp.key != Key::Enter) return;

        if (ctx.editorPalette.trashArmed) {
            ctx.editorBoard.setPiece(ctx.cursorSquare, Piece{});
            return;
        }
        if (ctx.editorPalette.armedPiece.has_value()) {
            Piece p = *ctx.editorPalette.armedPiece;
            if (p.type == PieceType::KING) {
                Square existing = ctx.editorBoard.kingSquare(p.color);
                if (existing != NO_SQUARE && existing != ctx.cursorSquare) {
                    ctx.statusMessage = "Only one king per color.";
                    return;
                }
            }
            if (p.type == PieceType::PAWN && (rankOf(ctx.cursorSquare) == 0 || rankOf(ctx.cursorSquare) == 7)) {
                ctx.statusMessage = "Pawns can't be placed on the back rank.";
                return;
            }
            ctx.editorBoard.setPiece(ctx.cursorSquare, p);
            ctx.statusMessage.clear();
        }
        return;
    }

    // Palette focused
    static const int rowWidth[3] = {6, 6, 4};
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
        ctx.editorPalette.armedPiece = Piece{typesByCol[col], color};
        ctx.editorPalette.trashArmed = false;
        return;
    }

    // row == 2: Trash / ClearAll / ImportFEN / Exit
    CommandOutcome outcome;
    switch (col) {
        case 0:
            ctx.editorPalette.trashArmed = true;
            ctx.editorPalette.armedPiece.reset();
            break;
        case 1:
            ctx.confirm.purpose = ConfirmPurpose::ClearBoard;
            ctx.confirm.prompt = "Clear the entire board?";
            ctx.confirm.index = 0;
            break;
        case 2: {
            ui::BoardHighlights noHighlights;
            ui::renderFrame(ctx, ctx.editorBoard, noHighlights);
            std::cout << " Paste FEN: " << std::flush;
            input::LineInput line = input::readLine();
            if (!line.cancelled && !line.text.empty()) {
                if (router.tryHandle("/ifen " + line.text, ctx, outcome)) ctx.statusMessage = outcome.message;
            }
            break;
        }
        case 3:
            router.tryHandle("/exit", ctx, outcome);
            ctx.statusMessage = outcome.message;
            ctx.editorPalette = EditorPalette{};
            break;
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

        if (ctx.state == AppState::InGame && ctx.currentGameMode == GameMode::PvP && ctx.autoFlipForMover
            && ctx.result == GameResult::ONGOING) {
            ctx.whiteAtBottom = (ctx.board.sideToMove() == Color::WHITE);
        }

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
            if (!ctx.gameMenu.focused) highlights.cursorSquare = ctx.cursorSquare;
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
            if (!ctx.editorPalette.focused) highlights.cursorSquare = ctx.cursorSquare;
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
        if (kp.key == Key::None) { ctx.quitRequested = true; break; }

        if (kp.key == Key::OpenCommandLine) { runChat(ctx, router, legalMoves); continue; }
        if (ctx.confirm.active()) { handleConfirmKey(ctx, kp); continue; }
        if (kp.key == Key::CtrlC) {
            if (ctx.selectedSquare.has_value()) ctx.selectedSquare.reset();
            else if (ctx.gameMenu.focused) ctx.gameMenu.focused = false;
            else if (ctx.editorPalette.focused) ctx.editorPalette.focused = false;
            else if (ctx.menu.subScreen != MenuSubScreen::None) ctx.menu.subScreen = MenuSubScreen::None;
            continue;
        }

        if (ctx.state == AppState::MainMenu) {
            switch (ctx.menu.subScreen) {
                case MenuSubScreen::None:       handleMenuRootKey(ctx, router, kp); break;
                case MenuSubScreen::ModeSelect: handleModeSelectKey(ctx, router, kp); break;
                case MenuSubScreen::Theme:
                    if (kp.key == Key::Enter && ctx.menu.themeList.index >= 0 && ctx.menu.themeList.index <= 3) {
                        handleThemeFieldEdit(ctx);
                    } else {
                        handleThemeKey(ctx, kp);
                    }
                    break;
                case MenuSubScreen::Settings:   handleSettingsKey(ctx, kp); break;
                case MenuSubScreen::GameRules:  handleGameRulesKey(ctx, kp); break;
                case MenuSubScreen::Help:       handleTextPageKey(ctx, kp, content::helpLines().size()); break;
                case MenuSubScreen::About:      handleTextPageKey(ctx, kp, content::aboutLines().size()); break;
            }
            continue;
        }

        if (ctx.state == AppState::InGame && ctx.result == GameResult::ONGOING) {
            handleGameKey(ctx, router, kp, legalMoves);
            continue;
        }
        if (ctx.state == AppState::InEditor) {
            handleEditorKey(ctx, router, kp);
            continue;
        }
        // InAnalysis / a finished InGame: no cursor interactions defined
        // yet beyond what's already handled above; press T for commands.
    }
    }

    if (ctx.quitRequested) std::cout << "\nGoodbye!\n";
    return 0;
}
