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
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include "app_context.hpp"
#include "command.hpp"
#include "content_text.hpp"
#include "notation.hpp"
#include "puzzle_gen.hpp"
#include "settings_persistence.hpp"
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

// Applies a move to ctx.board, records it (with undo info) in ctx.history,
// and clears the redo stack — playing any new move (as opposed to a Redo)
// always forgets whatever future was undone.
void commitMove(AppContext& ctx, const Move& move, const std::vector<Move>& legalMoves) {
    std::string san = moveToSAN(ctx.board, move, legalMoves);
    Color mover = ctx.board.sideToMove();
    UndoInfo undo;
    ctx.board.makeMove(move, undo);
    ctx.history.push_back(HistoryEntry{move, san, mover, undo});
    ctx.redoStack.clear();
}

char promotionUciChar(PieceType t) {
    switch (t) {
        case PieceType::QUEEN:  return 'q';
        case PieceType::ROOK:   return 'r';
        case PieceType::BISHOP: return 'b';
        case PieceType::KNIGHT: return 'n';
        default: return '\0';
    }
}

std::string moveToUci(const Move& m) {
    std::string s = squareToString(m.from) + squareToString(m.to);
    char p = promotionUciChar(m.promotion);
    if (p) s += p;
    return s;
}

// Called once per frame while a PvE/EvE game is ongoing. If it's an
// engine's turn, blocks for that engine's search and plays whatever move
// it returns; a human's turn (nullptr on that side) is a no-op. A
// disconnect at any point during this ends the game the same way
// resigning would, crediting the other side — it's the same outcome a
// human dropping out mid-game would produce.
void playEngineTurnIfNeeded(AppContext& ctx) {
    if (ctx.state != AppState::InGame || ctx.result != GameResult::ONGOING) return;
    if (ctx.currentGameMode == GameMode::PvP) return;

    Color mover = ctx.board.sideToMove();
    UciEngine* engine = (mover == Color::WHITE) ? ctx.gameEngineWhite.get() : ctx.gameEngineBlack.get();
    if (!engine) return; // this side is human-controlled

    auto disconnect = [&](const std::string& reason) {
        ctx.result = (mover == Color::WHITE) ? GameResult::BLACK_WINS : GameResult::WHITE_WINS;
        ctx.resultReason = reason;
        ctx.statusMessage = "Engine disconnected — game ended.";
    };

    if (!engine->alive()) { disconnect("engine disconnected"); return; }

    engine->setPosition(ctx.board.toFEN());
    SearchLimits limits;
    limits.movetimeMs = 1000; // placeholder fixed think time until real time controls exist
    EngineResult result = engine->search(limits);

    if (!engine->alive()) { disconnect("engine disconnected"); return; }

    std::vector<Move> legalMoves = ctx.board.generateLegalMoves();
    const Move* matched = nullptr;
    for (const Move& m : legalMoves) {
        if (moveToUci(m) == result.bestMoveUci) { matched = &m; break; }
    }
    if (!matched) {
        // Defensive: a UCI-compliant engine shouldn't reach this, but an
        // unplayable reply must not spin the game forever retrying it.
        ctx.statusMessage = "Engine returned an unplayable move (" + result.bestMoveUci + ") — game paused.";
        ctx.gameEngineWhite.reset();
        ctx.gameEngineBlack.reset();
        return;
    }
    commitMove(ctx, *matched, legalMoves);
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
// back to move parsing. Used by the persistent command line (T) and the
// editor's Import FEN box.
std::string processTypedLine(AppContext& ctx, CommandRouter& router, const std::vector<Move>& legalMoves,
                              const std::string& typed) {
    CommandOutcome outcome;
    if (router.tryHandle(typed, ctx, outcome)) return outcome.message;
    if (ctx.state == AppState::InGame && ctx.result == GameResult::ONGOING && !typed.empty()) {
        auto matched = parseUserMove(typed, legalMoves, ctx.board);
        if (matched) {
            commitMove(ctx, *matched, legalMoves);
            ctx.selectedSquare.reset();
            return "";
        }
        return "Illegal move";
    }
    return "";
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
            ctx.menu.themePreview.reset(); // fresh mate-in-1 demo each time Theme opens
            break;
        case MainMenuItem::Settings:
            router.tryHandle("/s", ctx, outcome);
            ctx.statusMessage = outcome.message;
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

// Launches one engine process for a PvE/EvE game: connects, then replays
// every stored option value for it (same as /sendraw's session, but this
// one belongs to the game itself and lives until the game ends).
std::unique_ptr<UciEngine> launchEngineForGame(AppContext& ctx, const std::string& id, std::string& error) {
    if (id.empty()) { error = "No engine chosen."; return nullptr; }
    EngineInfo* found = ctx.engineManager.find(id);
    if (!found) { error = "The chosen engine is no longer available."; return nullptr; }
    auto engine = std::make_unique<UciEngine>(*found);
    if (!engine->connect()) {
        error = "Couldn't start '" + found->displayName + "': " + engine->lastError();
        return nullptr;
    }
    for (const auto& [optName, value] : ctx.engineManager.optionValuesFor(id)) {
        engine->setOption(optName, value);
    }
    return engine;
}

// Starts a PvE or EvE game: launches whichever engine(s) that mode needs,
// then resets the board exactly like /n does. Leaves the New Game screen
// untouched (with an error in statusMessage) if an engine wasn't chosen or
// wouldn't start, so a broken engine never strands the person in a game
// with nothing controlling one of the sides.
void startEngineGame(AppContext& ctx, CommandRouter& router, GameMode mode) {
    std::string error;
    std::unique_ptr<UciEngine> white, black;

    if (mode == GameMode::PvE) {
        if (ctx.pveEngineId.empty()) { ctx.statusMessage = "Choose an engine first."; return; }
        auto engine = launchEngineForGame(ctx, ctx.pveEngineId, error);
        if (!engine) { ctx.statusMessage = error; return; }
        if (ctx.pveHumanIsWhite) black = std::move(engine); else white = std::move(engine);
    } else if (mode == GameMode::EvE) {
        if (ctx.eveWhiteEngineId.empty() || ctx.eveBlackEngineId.empty()) {
            ctx.statusMessage = "Choose both White's and Black's engines first.";
            return;
        }
        white = launchEngineForGame(ctx, ctx.eveWhiteEngineId, error);
        if (!white) { ctx.statusMessage = error; return; }
        black = launchEngineForGame(ctx, ctx.eveBlackEngineId, error);
        if (!black) { ctx.statusMessage = error; return; }
    } else {
        return; // PvP has its own path; this function is only for engine games
    }

    CommandOutcome outcome;
    router.tryHandle("/n", ctx, outcome);
    ctx.currentGameMode = mode;
    ctx.gameEngineWhite = std::move(white);
    ctx.gameEngineBlack = std::move(black);
    ctx.whiteAtBottom = (mode == GameMode::EvE) || ctx.pveHumanIsWhite;
    ctx.menu.subScreen = MenuSubScreen::None;
    ctx.statusMessage = outcome.message;
}

// Opens the Engine Settings overlay in "pick an opponent" mode: Enter on
// an engine row assigns it to `target` and closes the overlay, instead of
// opening that engine's option list.
void openEnginePicker(AppContext& ctx, EngineSettingsOverlay::PickTarget target) {
    ctx.engineManager.rescan();
    ctx.settingsOpen = true;
    ctx.engineSettingsUi.pane = EngineSettingsPane::EngineList;
    ctx.engineSettingsUi.engineList.index = 0;
    ctx.engineSettingsUi.pickTarget = target;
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
                startEngineGame(ctx, router, ctx.menu.modeSelection);
            }
        }
        return;
    }

    std::vector<std::string> items = {"Play", "Game rules", "Edit board"};
    if (ctx.menu.modeSelection == GameMode::PvP) items.push_back("Flip board");
    if (ctx.menu.modeSelection == GameMode::PvE) { items.push_back("Choose engine"); items.push_back("Play as"); }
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
    if (item == "Play") {
        if (ctx.menu.modeSelection == GameMode::PvP) {
            router.tryHandle("/n", ctx, outcome);
            ctx.currentGameMode = GameMode::PvP;
            ctx.statusMessage = outcome.message;
            ctx.menu.subScreen = MenuSubScreen::None;
        } else {
            startEngineGame(ctx, router, ctx.menu.modeSelection);
        }
    } else if (item == "Game rules") {
        ctx.menu.subScreen = MenuSubScreen::GameRules;
        ctx.menu.gameRulesList.index = 0;
    } else if (item == "Edit board") {
        // NOTE: no reset to the standard position here — ctx.editorBoard is
        // the persistent "next game" template (see the /n command), so
        // reopening the editor keeps whatever was last edited and saved.
        ctx.whiteAtBottom = true;
        ctx.editorPalette = EditorPalette{};
        ctx.state = AppState::InEditor;
        ctx.menu.subScreen = MenuSubScreen::None;
        ctx.statusMessage = "Editor opened.";
    } else if (item == "Flip board") {
        ctx.autoFlipForMover = !ctx.autoFlipForMover;
        ctx.statusMessage = std::string("Flip board: ") + (ctx.autoFlipForMover ? "on" : "off");
    } else if (item == "Choose engine") {
        openEnginePicker(ctx, EngineSettingsOverlay::PickTarget::PveOpponent);
    } else if (item == "White engine") {
        openEnginePicker(ctx, EngineSettingsOverlay::PickTarget::EveWhite);
    } else if (item == "Black engine") {
        openEnginePicker(ctx, EngineSettingsOverlay::PickTarget::EveBlack);
    } else if (item == "Play as") {
        ctx.pveHumanIsWhite = !ctx.pveHumanIsWhite;
        ctx.statusMessage = std::string("Playing as ") + (ctx.pveHumanIsWhite ? "White" : "Black") + ".";
    } else if (item == "Exit") {
        ctx.menu.subScreen = MenuSubScreen::None;
    }
}

// --- Theme screen ---
// A ready-to-show demo frame: the position right before the mating move,
// the position after, and what to highlight.
struct ThemePreviewFrame {
    Board before;
    Board after;
    Square moveFrom = NO_SQUARE;
    Square moveTo = NO_SQUARE;
    Square checkedKingSquare = NO_SQUARE;
};

ThemePreviewFrame generateOneThemePreviewFrame() {
    // Try for a richer, mid-game-looking position first (self-play +
    // verified mate-search); fall back to the fast bare-king skeleton
    // generator if it doesn't find one in time. This runs on a background
    // thread (see ThemePreviewProducer below), so taking a little while is
    // fine — it never blocks the UI.
    PuzzleGenParams params;
    params.maxOurMoves = 2;
    params.timePerAttempt = std::chrono::milliseconds(20);
    params.maxCandidatePositions = 30;
    params.minPlies = 8;
    params.maxPlies = 45;

    ThemePreviewFrame frame;
    if (auto puzzle = generatePuzzle(params)) {
        // Fast-forward to the position right before the final mating move,
        // so what's shown is always the actual checkmate (with a
        // guaranteed check to highlight) even if the line has more moves.
        Board before = puzzle->position;
        for (size_t i = 0; i + 1 < puzzle->line.size(); i++) {
            UndoInfo u;
            before.makeMove(puzzle->line[i], u);
        }
        Move finalMove = puzzle->line.back();
        Board after = before;
        UndoInfo u2;
        after.makeMove(finalMove, u2);

        frame.before = before;
        frame.after = after;
        frame.moveFrom = finalMove.from;
        frame.moveTo = finalMove.to;
        frame.checkedKingSquare = after.kingSquare(after.sideToMove());
        return frame;
    }

    // Fallback: always succeeds, just less visually busy.
    while (true) {
        auto mate = generateRandomMateIn1();
        if (mate) {
            frame.before = mate->before;
            frame.after = mate->after;
            frame.moveFrom = mate->mateMove.from;
            frame.moveTo = mate->mateMove.to;
            frame.checkedKingSquare = mate->after.kingSquare(mate->after.sideToMove());
            return frame;
        }
        // generateRandomMateIn1() failing is vanishingly unlikely; loop
        // rather than return a half-built frame.
    }
}

// Generates Theme-preview frames on a dedicated background thread, one
// ahead of what's currently shown, so tickThemePreview() never blocks the
// main loop (and therefore never makes cursor/menu input feel laggy) no
// matter how long a given generation attempt takes. Lives for the whole
// process (see the function-local static below) — idle and thread-safe to
// leave sitting with a frame ready even while the Theme screen is closed.
class ThemePreviewProducer {
public:
    ThemePreviewProducer() {
        worker_ = std::thread([this] { workerLoop(); });
    }
    ~ThemePreviewProducer() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            stop_ = true;
        }
        cv_.notify_all();
        if (worker_.joinable()) worker_.join();
    }

    // Non-blocking: returns a frame if the worker has one ready, else
    // nullopt (call again next tick — the worker is almost always ahead).
    std::optional<ThemePreviewFrame> tryTakeNext() {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!ready_) return std::nullopt;
        ThemePreviewFrame frame = *ready_;
        ready_.reset();
        cv_.notify_all(); // wake the worker to start on the next one
        return frame;
    }

private:
    void workerLoop() {
        while (true) {
            {
                std::unique_lock<std::mutex> lock(mutex_);
                cv_.wait(lock, [this] { return stop_ || !ready_.has_value(); });
                if (stop_) return;
            }
            ThemePreviewFrame frame = generateOneThemePreviewFrame();
            std::lock_guard<std::mutex> lock(mutex_);
            if (stop_) return;
            ready_ = frame;
        }
    }

    std::thread worker_;
    std::mutex mutex_;
    std::condition_variable cv_;
    std::optional<ThemePreviewFrame> ready_;
    bool stop_ = false;
};

// Advances the Theme screen's live mate-in-1 demo: pulls a fresh one from
// the background producer the first time it's called after Theme opens,
// then flips from "before" to "after" (with highlights) partway through
// each cycle, then loops.
void tickThemePreview(ThemePreviewState& state) {
    static ThemePreviewProducer producer;
    auto now = std::chrono::steady_clock::now();

    // If the cycle just ended, drop back to "uninitialized" first, so the
    // regeneration below runs in this SAME call — otherwise there'd be one
    // visible frame of the fallback standard-position board every cycle.
    if (state.initialized && state.showingAfter) {
        long elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(now - state.phaseStart).count();
        if (elapsedMs >= ThemePreviewState::kCycleMs) state.initialized = false;
    }

    if (!state.initialized) {
        auto frame = producer.tryTakeNext();
        if (!frame) return; // not ready yet — the producer is almost always ahead; try again next tick
        state.beforeBoard = frame->before;
        state.afterBoard = frame->after;
        state.moveFrom = frame->moveFrom;
        state.moveTo = frame->moveTo;
        state.checkedKingSquare = frame->checkedKingSquare;
        state.phaseStart = now;
        state.showingAfter = false;
        state.initialized = true;
        return;
    }

    long elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(now - state.phaseStart).count();
    if (!state.showingAfter && elapsedMs >= ThemePreviewState::kRevealAfterMs) {
        state.showingAfter = true;
    }
}

void handleThemeKey(AppContext& ctx, const KeyPress& kp) {
    if (kp.key == Key::Escape) { ctx.menu.subScreen = MenuSubScreen::None; return; }
    if (kp.key == Key::Up)   { ctx.menu.themeList.move(-1, 7); return; }
    if (kp.key == Key::Down) { ctx.menu.themeList.move(1, 7); return; }
    if (kp.key != Key::Enter) return;

    ui::Theme& theme = ctx.settings.theme;
    switch (ctx.menu.themeList.index) {
        case 4: { // shape cycle
            theme.pieceShape = (theme.pieceShape == ui::PieceShape::Normal) ? ui::PieceShape::Letter
                              : (theme.pieceShape == ui::PieceShape::Letter) ? ui::PieceShape::Blindfold
                              : ui::PieceShape::Normal;
            saveSettings(ctx.settings);
            return;
        }
        case 5: // show coordinates toggle
            theme.showCoordinates = !theme.showCoordinates;
            saveSettings(ctx.settings);
            return;
        case 6: ctx.menu.subScreen = MenuSubScreen::None; return; // Exit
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
    saveSettings(ctx.settings); // Settings/Theme autosave on every change — no manual "Save" step
}

// --- Engine Settings overlay ---
// Two panes: the discovered-engine list, and (once one is opened) that
// engine's UCI options. Both share one Escape/Up/Down pattern; Enter's
// meaning depends on which row and pane, handled by row index below.
void handleEngineOptionValueEdit(AppContext& ctx, EngineInfo& engine, const UciOptionSpec& spec) {
    ctx.menu.themeEditingField = true; // reuse the same "block redraw, prompt inline" flag
    ui::BoardHighlights noHighlights; Board dummy;
    ui::renderFrame(ctx, dummy, noHighlights);
    std::cout << " " << spec.name;
    if (spec.type == UciOptionType::Spin) std::cout << " (" << spec.min << ".." << spec.max << ")";
    if (spec.type == UciOptionType::Combo && !spec.comboVars.empty()) {
        std::cout << " (one of:";
        for (const auto& v : spec.comboVars) std::cout << " " << v;
        std::cout << ")";
    }
    std::cout << ": " << std::flush;

    input::LineInput line = input::readLine();
    ctx.menu.themeEditingField = false;
    if (line.cancelled || line.text.empty()) return;

    if (spec.type == UciOptionType::Spin) {
        try {
            long v = std::stol(line.text);
            if (spec.max > spec.min) v = std::clamp(v, spec.min, spec.max);
            ctx.engineManager.setOptionValue(engine.id, spec.name, std::to_string(v));
        } catch (...) { ctx.statusMessage = "Not a number."; return; }
    } else if (spec.type == UciOptionType::Combo) {
        if (!spec.comboVars.empty() &&
            std::find(spec.comboVars.begin(), spec.comboVars.end(), line.text) == spec.comboVars.end()) {
            ctx.statusMessage = "Not one of this option's allowed values.";
            return;
        }
        ctx.engineManager.setOptionValue(engine.id, spec.name, line.text);
    } else {
        ctx.engineManager.setOptionValue(engine.id, spec.name, line.text);
    }

    if (ctx.activeEngineSession && ctx.activeEngineSession->info().id == engine.id && ctx.activeEngineSession->alive()) {
        auto values = ctx.engineManager.optionValuesFor(engine.id);
        ctx.activeEngineSession->setOption(spec.name, values[spec.name]);
    }
    ctx.statusMessage = spec.name + " updated.";
}

void handleSettingsKey(AppContext& ctx, const KeyPress& kp) {
    auto& ui_ = ctx.engineSettingsUi;

    if (ui_.pane == EngineSettingsPane::EngineList) {
        int rowCount = static_cast<int>(ctx.engineManager.engines().size()) + 2; // + Rescan + Exit
        if (kp.key == Key::Escape) { ctx.settingsOpen = false; ui_.pickTarget = EngineSettingsOverlay::PickTarget::None; return; }
        if (kp.key == Key::Up)   { ui_.engineList.move(-1, rowCount); return; }
        if (kp.key == Key::Down) { ui_.engineList.move(1, rowCount); return; }
        if (kp.key != Key::Enter) return;

        const auto& engines = ctx.engineManager.engines();
        int idx = ui_.engineList.index;
        if (idx < static_cast<int>(engines.size())) {
            std::string id = engines[idx].id;
            if (ui_.pickTarget != EngineSettingsOverlay::PickTarget::None) {
                switch (ui_.pickTarget) {
                    case EngineSettingsOverlay::PickTarget::PveOpponent: ctx.pveEngineId = id; break;
                    case EngineSettingsOverlay::PickTarget::EveWhite:    ctx.eveWhiteEngineId = id; break;
                    case EngineSettingsOverlay::PickTarget::EveBlack:    ctx.eveBlackEngineId = id; break;
                    default: break;
                }
                ctx.statusMessage = (engines[idx].queried ? engines[idx].displayName : engines[idx].id) + " selected.";
                ui_.pickTarget = EngineSettingsOverlay::PickTarget::None;
                ctx.settingsOpen = false;
                return;
            }
            std::string error;
            if (!ctx.engineManager.queryOptions(id, error)) { ctx.statusMessage = error; return; }
            ui_.openEngineId = id;
            ui_.pane = EngineSettingsPane::OptionList;
            ui_.optionList.index = 0;
        } else if (idx == static_cast<int>(engines.size())) {
            ctx.engineManager.rescan();
            ui_.engineList.index = 0;
            ctx.statusMessage = "Rescanned engines folder.";
        } else {
            ui_.pickTarget = EngineSettingsOverlay::PickTarget::None;
            ctx.settingsOpen = false;
        }
        return;
    }

    // pane == OptionList
    EngineInfo* engine = ctx.engineManager.find(ui_.openEngineId);
    if (!engine) { ui_.pane = EngineSettingsPane::EngineList; return; }
    int rowCount = static_cast<int>(engine->options.size()) + 2; // + Set default + Back

    if (kp.key == Key::Escape) { ui_.pane = EngineSettingsPane::EngineList; return; }
    if (kp.key == Key::Up)   { ui_.optionList.move(-1, rowCount); return; }
    if (kp.key == Key::Down) { ui_.optionList.move(1, rowCount); return; }

    int idx = ui_.optionList.index;
    if (idx < static_cast<int>(engine->options.size())) {
        const UciOptionSpec& spec = engine->options[idx];
        auto values = ctx.engineManager.optionValuesFor(engine->id);
        std::string current = values.count(spec.name) ? values[spec.name] : spec.defaultValue;

        if (kp.key == Key::Left || kp.key == Key::Right) {
            int dir = (kp.key == Key::Right) ? 1 : -1;
            if (spec.type == UciOptionType::Spin) {
                long v = 0;
                try { v = std::stol(current); } catch (...) { v = 0; }
                v += dir;
                if (spec.max > spec.min) v = std::clamp(v, spec.min, spec.max);
                ctx.engineManager.setOptionValue(engine->id, spec.name, std::to_string(v));
            } else if (spec.type == UciOptionType::Combo && !spec.comboVars.empty()) {
                auto it = std::find(spec.comboVars.begin(), spec.comboVars.end(), current);
                size_t pos = (it == spec.comboVars.end()) ? 0 : static_cast<size_t>(it - spec.comboVars.begin());
                size_t n = spec.comboVars.size();
                pos = (pos + n + static_cast<size_t>(dir)) % n;
                ctx.engineManager.setOptionValue(engine->id, spec.name, spec.comboVars[pos]);
            } else {
                return;
            }
            if (ctx.activeEngineSession && ctx.activeEngineSession->info().id == engine->id && ctx.activeEngineSession->alive()) {
                auto updated = ctx.engineManager.optionValuesFor(engine->id);
                ctx.activeEngineSession->setOption(spec.name, updated[spec.name]);
            }
            return;
        }

        if (kp.key != Key::Enter) return;
        switch (spec.type) {
            case UciOptionType::Check: {
                std::string next = (current == "true") ? "false" : "true";
                ctx.engineManager.setOptionValue(engine->id, spec.name, next);
                if (ctx.activeEngineSession && ctx.activeEngineSession->info().id == engine->id && ctx.activeEngineSession->alive())
                    ctx.activeEngineSession->setOption(spec.name, next);
                break;
            }
            case UciOptionType::Button:
                if (ctx.activeEngineSession && ctx.activeEngineSession->info().id == engine->id && ctx.activeEngineSession->alive()) {
                    ctx.activeEngineSession->setOption(spec.name, "");
                    ctx.statusMessage = spec.name + " sent.";
                } else {
                    ctx.statusMessage = "Buttons only take effect while this engine has an active session (e.g. after /sendraw).";
                }
                break;
            case UciOptionType::Spin:
            case UciOptionType::Combo:
            case UciOptionType::String:
                handleEngineOptionValueEdit(ctx, *engine, spec);
                break;
        }
        return;
    }

    if (kp.key != Key::Enter) return;
    if (idx == static_cast<int>(engine->options.size())) {
        ctx.engineManager.setDefaultEngineId(engine->id);
        ctx.statusMessage = engine->displayName + " set as the default engine.";
    } else {
        ui_.pane = EngineSettingsPane::EngineList;
    }
}

// --- Game Rules screen ---
// Game rules are saved/loaded manually and ALWAYS manually — never
// autosaved, and never auto-imported at startup (unlike Theme/Settings).
void handleGameRulesKey(AppContext& ctx, const KeyPress& kp) {
    if (kp.key == Key::Escape) { ctx.menu.subScreen = MenuSubScreen::ModeSelect; return; }
    if (kp.key == Key::Up)   { ctx.menu.gameRulesList.move(-1, 6); return; }
    if (kp.key == Key::Down) { ctx.menu.gameRulesList.move(1, 6); return; }
    if (kp.key != Key::Enter) return;
    switch (ctx.menu.gameRulesList.index) {
        case 0: ctx.rules.showLegalMoves = !ctx.rules.showLegalMoves; break;
        case 1: ctx.rules.showAllLegalMoves = !ctx.rules.showAllLegalMoves; break;
        case 2: ctx.rules.fiftyMoveRule = !ctx.rules.fiftyMoveRule; break;
        case 3:
            ctx.statusMessage = saveGameRules(ctx.rules) ? "Game rules saved." : "Couldn't save game rules (no writable HOME?).";
            break;
        case 4:
            ctx.statusMessage = loadGameRules(ctx.rules) ? "Game rules loaded." : "No saved game rules found.";
            break;
        case 5: ctx.menu.subScreen = MenuSubScreen::ModeSelect; break;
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
// Takes back the last move: restores the board via its stored UndoInfo and
// moves the entry from history onto the redo stack. Also un-ends a just-
// finished game (checkmate/stalemate/etc.) back to ONGOING, since taking
// back the final move necessarily returns to a position with a legal reply
// — the next frame's legality check confirms and corrects this either way.
void undoLastMove(AppContext& ctx) {
    if (ctx.history.empty()) return;
    HistoryEntry entry = ctx.history.back();
    ctx.history.pop_back();
    ctx.board.unmakeMove(entry.undo);
    ctx.redoStack.push_back(entry);
    ctx.result = GameResult::ONGOING;
    ctx.resultReason.clear();
    ctx.selectedSquare.reset();
}

// Re-applies the most recently undone move. Deliberately does NOT go
// through commitMove() (which would clear the redo stack we're popping
// from) — this is the one case where playing a move must NOT forget the
// rest of the redo stack above it.
void redoLastMove(AppContext& ctx) {
    if (ctx.redoStack.empty()) return;
    HistoryEntry entry = ctx.redoStack.back();
    ctx.redoStack.pop_back();
    UndoInfo freshUndo;
    ctx.board.makeMove(entry.move, freshUndo);
    ctx.history.push_back(HistoryEntry{entry.move, entry.san, entry.movedBy, freshUndo});
    ctx.selectedSquare.reset();
}

void handleGameKey(AppContext& ctx, CommandRouter& router, const KeyPress& kp, const std::vector<Move>& legalMoves) {
    bool gameOver = (ctx.result != GameResult::ONGOING);
    if (gameOver) ctx.gameMenu.focused = true; // nothing left to do on the board itself

    if (ctx.gameMenu.focused) {
        std::vector<std::string> labels = gameActionLabels(ctx);
        int itemCount = static_cast<int>(labels.size());
        if (kp.key == Key::Up)   { ctx.gameMenu.list.move(-1, itemCount); return; }
        if (kp.key == Key::Down) { ctx.gameMenu.list.move(1, itemCount); return; }
        if ((kp.key == Key::Left || kp.key == Key::Escape) && !gameOver) { ctx.gameMenu.focused = false; return; }
        if (kp.key != Key::Enter) return;

        const std::string& item = labels[ctx.gameMenu.list.index];
        CommandOutcome outcome;
        if (item == "Undo") {
            undoLastMove(ctx);
            ctx.statusMessage = "Move undone.";
            ctx.gameMenu.list.index = std::min(ctx.gameMenu.list.index, static_cast<int>(gameActionLabels(ctx).size()) - 1);
        } else if (item == "Redo") {
            redoLastMove(ctx);
            ctx.statusMessage = "Move redone.";
            ctx.gameMenu.list.index = std::min(ctx.gameMenu.list.index, static_cast<int>(gameActionLabels(ctx).size()) - 1);
        } else if (item == "Resign") {
            router.tryHandle("/r", ctx, outcome);
            ctx.statusMessage = outcome.message;
        } else if (item == "Draw") {
            router.tryHandle("/d", ctx, outcome);
            ctx.statusMessage = outcome.message;
        } else if (item == "New game") {
            router.tryHandle("/n", ctx, outcome);
            ctx.statusMessage = outcome.message;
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
        commitMove(ctx, *chosen, legalMoves);
        ctx.selectedSquare.reset();
        return;
    }

    Piece other = ctx.board.pieceAt(ctx.cursorSquare);
    if (!other.isEmpty() && other.color == ctx.board.sideToMove()) ctx.selectedSquare = ctx.cursorSquare;
    else ctx.selectedSquare.reset();
}

// --- Editor: castling-rights toggle sub-screen ---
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
            ctx.editorPalette.armedFromBoardSquare.reset();
            ctx.editorPalette.trashArmed = false;
            return;
        }
        if (kp.key != Key::Enter) return;

        if (ctx.editorPalette.trashArmed) {
            ctx.editorBoard.setPiece(ctx.cursorSquare, Piece{});
            return;
        }

        if (!ctx.editorPalette.armedPiece.has_value()) {
            // Nothing armed yet: pick up whatever's on this square (if
            // anything) straight off the board, so pieces can be moved
            // from one square to another, not just placed fresh from the
            // palette.
            Piece existing = ctx.editorBoard.pieceAt(ctx.cursorSquare);
            if (!existing.isEmpty()) {
                ctx.editorPalette.armedPiece = existing;
                ctx.editorPalette.armedFromBoardSquare = ctx.cursorSquare;
            }
            return;
        }

        // Something is armed (from the palette or picked up off the board):
        // try to place it here.
        Square source = ctx.editorPalette.armedFromBoardSquare.value_or(NO_SQUARE);
        if (ctx.cursorSquare == source) { // placed back on itself: just cancel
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
        }
        ctx.editorPalette.armedPiece.reset();
        ctx.editorPalette.armedFromBoardSquare.reset();
        ctx.statusMessage.clear();
        return;
    }

    // Palette focused
    static const int rowWidth[3] = {6, 6, 6};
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
        ctx.editorPalette.armedFromBoardSquare.reset();
        ctx.editorPalette.trashArmed = false;
        return;
    }

    // row == 2: Trash / ClearAll / ImportFEN / Save&Play / Castling / Exit
    CommandOutcome outcome;
    switch (col) {
        case 0:
            ctx.editorPalette.trashArmed = true;
            ctx.editorPalette.armedPiece.reset();
            ctx.editorPalette.armedFromBoardSquare.reset();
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
        case 3: // Save — persists the position (already live in ctx.editorBoard)
                // and returns to the New Game menu without starting a game,
                // so Game Rules or other settings can still be changed first.
            ctx.state = AppState::MainMenu;
            ctx.menu.subScreen = MenuSubScreen::ModeSelect;
            ctx.editorPalette = EditorPalette{};
            ctx.statusMessage = "Position saved. Press Play when ready.";
            break;
        case 4: // Castling rights
            ctx.editorCastling.active = true;
            ctx.editorCastling.list.index = 0;
            break;
        case 5: // Exit
            router.tryHandle("/exit", ctx, outcome);
            ctx.statusMessage = outcome.message;
            ctx.editorPalette = EditorPalette{};
            break;
    }
}

// --- Analysis: board cursor + the single-item Exit panel ---
void handleAnalysisKey(AppContext& ctx, CommandRouter& router, const KeyPress& kp) {
    if (ctx.analysisMenuFocused) {
        if (kp.key == Key::Left || kp.key == Key::Escape) { ctx.analysisMenuFocused = false; return; }
        if (kp.key != Key::Enter) return;
        CommandOutcome outcome;
        router.tryHandle("/exit", ctx, outcome);
        ctx.statusMessage = outcome.message;
        ctx.analysisMenuFocused = false;
        return;
    }
    if (kp.key == Key::Right && fileOf(ctx.cursorSquare) == 7) { ctx.analysisMenuFocused = true; return; }
    if (kp.key == Key::Up || kp.key == Key::Down || kp.key == Key::Left || kp.key == Key::Right) {
        ctx.cursorSquare = moveCursor(ctx.cursorSquare, kp.key, ctx.whiteAtBottom);
        return;
    }
}

} // namespace

int main(int argc, char** argv) {
    AppContext ctx;
    CommandRouter router;
    loadSettings(ctx.settings); // silently keeps defaults if no file exists yet
    ctx.engineManager.init(argc > 0 ? argv[0] : "");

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

        playEngineTurnIfNeeded(ctx);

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
                if (ctx.rules.showLegalMoves) {
                    for (const Move& m : legalMoves) if (m.from == *ctx.selectedSquare) highlights.legalDestinations.push_back(m.to);
                }
            } else if (ctx.rules.showAllLegalMoves) {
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
            } else if (ctx.rules.fiftyMoveRule && ctx.board.halfmoveClock() >= 100) {
                ctx.result = GameResult::DRAW;
                ctx.resultReason = "fifty-move rule";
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

        bool inThemeScreen = (ctx.state == AppState::MainMenu && ctx.menu.subScreen == MenuSubScreen::Theme
                              && !ctx.menu.themeEditingField);
        if (inThemeScreen) tickThemePreview(ctx.menu.themePreview);

        std::string savedStatus = ctx.statusMessage;
        if (savedStatus.empty()) savedStatus = autoStatusLine(ctx, ctx.board, inCheck);
        ctx.statusMessage = savedStatus;
        ui::renderFrame(ctx, activeBoard, highlights);
        ctx.statusMessage.clear();

        // While the command line is open, read a whole line instead of a
        // single key — but the screen behind it (board/menu/whatever) was
        // just rendered normally above, so it stays visible underneath.
        if (ctx.chatOpen) {
            input::LineInput line = input::readLine();
            if (line.cancelled) { ctx.chatOpen = false; continue; }
            if (!line.text.empty()) ctx.statusMessage = processTypedLine(ctx, router, legalMoves, line.text);
            continue;
        }

        // The Theme screen's live mate-in-1 demo needs to keep animating
        // even with no key pressed, so it polls with a short timeout there;
        // an EvE game needs the same thing so the second engine gets to
        // move without waiting on a keypress that will never come (there's
        // no human turn in EvE at all). Everywhere else we still block
        // indefinitely (no busy-waiting).
        bool eveTicking = (ctx.state == AppState::InGame && ctx.currentGameMode == GameMode::EvE
                            && ctx.result == GameResult::ONGOING);
        KeyPress kp = input::readKey((inThemeScreen || eveTicking) ? 120 : -1);
        if (kp.key == Key::Timeout) continue;
        if (kp.key == Key::None) { ctx.quitRequested = true; break; }

        if (ctx.confirm.active()) { handleConfirmKey(ctx, kp); continue; }
        if (kp.key == Key::OpenCommandLine) { ctx.chatOpen = true; continue; }
        if (kp.key == Key::CtrlC) {
            if (ctx.selectedSquare.has_value()) ctx.selectedSquare.reset();
            else if (ctx.settingsOpen) ctx.settingsOpen = false;
            else if (ctx.gameMenu.focused) ctx.gameMenu.focused = false;
            else if (ctx.editorPalette.focused) ctx.editorPalette.focused = false;
            else if (ctx.menu.subScreen != MenuSubScreen::None) ctx.menu.subScreen = MenuSubScreen::None;
            continue;
        }
        if (ctx.settingsOpen) { handleSettingsKey(ctx, kp); continue; }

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
                case MenuSubScreen::GameRules:  handleGameRulesKey(ctx, kp); break;
                case MenuSubScreen::Help:       handleTextPageKey(ctx, kp, content::helpLines().size()); break;
                case MenuSubScreen::About:      handleTextPageKey(ctx, kp, content::aboutLines().size()); break;
            }
            continue;
        }

        if (ctx.state == AppState::InGame) {
            handleGameKey(ctx, router, kp, legalMoves);
            continue;
        }
        if (ctx.state == AppState::InEditor) {
            if (ctx.editorCastling.active) {
                handleEditorCastlingKey(ctx, kp);
            } else {
                handleEditorKey(ctx, router, kp);
            }
            continue;
        }
        if (ctx.state == AppState::InAnalysis) {
            handleAnalysisKey(ctx, router, kp);
            continue;
        }
    }
    }

    if (ctx.quitRequested) std::cout << "\nGoodbye!\n";
    return 0;
}
