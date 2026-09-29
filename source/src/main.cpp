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
#include <cctype>
#include <condition_variable>
#include <fstream>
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

void pumpEngineTurn(AppContext& ctx) {
    if (ctx.state != AppState::InGame || ctx.result != GameResult::ONGOING) return;
    if (ctx.currentGameMode == GameMode::PvP) return;

    Color mover = ctx.board.sideToMove();
    UciEngine* engine = (mover == Color::WHITE) ? ctx.gameEngineWhite.get() : ctx.gameEngineBlack.get();
    if (!engine) return;

    auto disconnect = [&](const std::string& reason) {
        ctx.result = (mover == Color::WHITE) ? GameResult::BLACK_WINS : GameResult::WHITE_WINS;
        ctx.resultReason = reason;
        ctx.statusMessage = "Engine disconnected — game ended.";
    };

    if (!engine->isSearching()) {
        if (!engine->alive()) { disconnect("engine disconnected"); return; }
        engine->setPosition(ctx.board.toFEN());
        EngineGameSettings engineSettings = ctx.engineManager.gameSettings(engine->info().id);
        SearchLimits limits;
        limits.depth = engineSettings.depth;
        limits.movetimeMs = engineSettings.thinkTimeMs;
        engine->startSearch(limits);
        return;
    }

    auto polled = engine->pollSearch(30);
    if (!polled) return;
    if (!engine->alive()) { disconnect("engine disconnected"); return; }

    std::vector<Move> legalMoves = ctx.board.generateLegalMoves();
    const Move* matched = nullptr;
    for (const Move& m : legalMoves) {
        if (moveToUci(m) == polled->bestMoveUci) { matched = &m; break; }
    }
    if (!matched) {
        ctx.statusMessage = "Engine returned an unplayable move (" + polled->bestMoveUci + ") — game paused.";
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
            ctx.menu.subScreen = MenuSubScreen::AnalysisSetup;
            ctx.menu.analysisSetupList.index = 0;
            break;
        case MainMenuItem::Theme:
            ctx.menu.subScreen = MenuSubScreen::Theme;
            ctx.menu.themeList.index = 0;
            ctx.menu.themeEditingField = false;
            ctx.menu.themePreview.reset();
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
        return;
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

void openEnginePicker(AppContext& ctx, EngineSettingsOverlay::PickTarget target) {
    ctx.engineManager.rescan();
    ctx.settingsOpen = true;
    ctx.engineSettingsUi.pane = EngineSettingsPane::EngineList;
    ctx.engineSettingsUi.engineList.index = 0;
    ctx.engineSettingsUi.pickTarget = target;
}

bool promptNonNegativeInt(AppContext& ctx, const std::string& prompt, int& out) {
    ctx.menu.themeEditingField = true;
    ui::BoardHighlights noHighlights; Board dummy;
    ui::renderFrame(ctx, dummy, noHighlights);
    std::cout << " " << prompt << ": " << std::flush;
    input::LineInput line = input::readLine();
    ctx.menu.themeEditingField = false;
    if (line.cancelled || line.text.empty()) return false;
    try {
        int v = std::stoi(line.text);
        if (v < 0) { ctx.statusMessage = "Must be 0 or more."; return false; }
        out = v;
        return true;
    } catch (...) { ctx.statusMessage = "Not a number."; return false; }
}

void editEngineLimit(AppContext& ctx, bool isDepth) {
    int v = 0;
    if (!promptNonNegativeInt(ctx, isDepth ? "Depth for hints (0 = unlimited)" : "Think time for hints in ms (0 = unlimited)", v)) return;
    if (isDepth) ctx.engineDepthLimit = v; else ctx.engineThinkTimeMs = v;
    saveEngineLimits(ctx.engineDepthLimit, ctx.engineThinkTimeMs);
    ctx.statusMessage = (ctx.engineDepthLimit == 0 && ctx.engineThinkTimeMs == 0)
        ? "Both unlimited: hints and Evaluate fall back to 5 seconds so they can't hang."
        : std::string(isDepth ? "Depth" : "Think time") + " updated.";
}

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
    if (ctx.menu.modeSelection != GameMode::EvE) { items.push_back("Depth"); items.push_back("Think time"); }
    if (ctx.menu.modeSelection == GameMode::PvP) items.push_back("Flip board");
    if (ctx.menu.modeSelection == GameMode::PvE) { items.push_back("Choose engine"); items.push_back("Play as"); items.push_back("Engine info"); }
    if (ctx.menu.modeSelection == GameMode::EvE) { items.push_back("White engine"); items.push_back("Black engine"); }
    items.push_back("Exit");

    if (kp.key == Key::Up) {
        if (ctx.menu.modeBarIndex <= 0) { ctx.menu.modeBarIndex = -1; return; }
        ctx.menu.modeBarIndex--;
        return;
    }
    if (kp.key == Key::Down) {
        int n = static_cast<int>(items.size());
        ctx.menu.modeBarIndex = std::min(ctx.menu.modeBarIndex + 1, n - 1);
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

        ctx.whiteAtBottom = true;
        ctx.editorPalette = EditorPalette{};
        ctx.state = AppState::InEditor;
        ctx.menu.subScreen = MenuSubScreen::None;
        ctx.statusMessage = "Editor opened.";
    } else if (item == "Engine info") {
        if (ctx.pveEngineId.empty()) {
            ctx.statusMessage = "Choose an engine first.";
        } else {
            EngineGameSettings gs = ctx.engineManager.gameSettings(ctx.pveEngineId);
            gs.showInfo = !gs.showInfo;
            ctx.engineManager.setGameSettings(ctx.pveEngineId, gs);
            ctx.statusMessage = std::string("Engine info: ") + (gs.showInfo ? "on" : "off");
        }
    } else if (item == "Depth" || item == "Think time") {
        editEngineLimit(ctx, item == "Depth");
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

struct ThemePreviewFrame {
    Board before;
    Board after;
    Square moveFrom = NO_SQUARE;
    Square moveTo = NO_SQUARE;
    Square checkedKingSquare = NO_SQUARE;
};

ThemePreviewFrame generateOneThemePreviewFrame() {

    PuzzleGenParams params;
    params.maxOurMoves = 2;
    params.timePerAttempt = std::chrono::milliseconds(20);
    params.maxCandidatePositions = 30;
    params.minPlies = 8;
    params.maxPlies = 45;

    ThemePreviewFrame frame;
    if (auto puzzle = generatePuzzle(params)) {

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

    }
}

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

    std::optional<ThemePreviewFrame> tryTakeNext() {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!ready_) return std::nullopt;
        ThemePreviewFrame frame = *ready_;
        ready_.reset();
        cv_.notify_all();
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

void tickThemePreview(ThemePreviewState& state) {
    static ThemePreviewProducer producer;
    auto now = std::chrono::steady_clock::now();

    if (state.initialized && state.showingAfter) {
        long elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(now - state.phaseStart).count();
        if (elapsedMs >= ThemePreviewState::kCycleMs) state.initialized = false;
    }

    if (!state.initialized) {
        auto frame = producer.tryTakeNext();
        if (!frame) return;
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
        case 4: {
            theme.pieceShape = (theme.pieceShape == ui::PieceShape::Normal) ? ui::PieceShape::Letter
                              : (theme.pieceShape == ui::PieceShape::Letter) ? ui::PieceShape::Blindfold
                              : ui::PieceShape::Normal;
            saveSettings(ctx.settings);
            return;
        }
        case 5:
            theme.showCoordinates = !theme.showCoordinates;
            saveSettings(ctx.settings);
            return;
        case 6: ctx.menu.subScreen = MenuSubScreen::None; return;
        default: break;
    }
}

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
    saveSettings(ctx.settings);
}

void handleEngineOptionValueEdit(AppContext& ctx, EngineInfo& engine, const UciOptionSpec& spec) {
    ctx.menu.themeEditingField = true;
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
        int rowCount = static_cast<int>(ctx.engineManager.engines().size()) + 2;
        if (kp.key == Key::Escape) { ctx.settingsOpen = false; ui_.pickTarget = EngineSettingsOverlay::PickTarget::None; return; }
        if (kp.key == Key::Up)   { ui_.engineList.move(-1, rowCount); return; }
        if (kp.key == Key::Down) { ui_.engineList.move(1, rowCount); return; }
        if (kp.key == Key::Right) {
            const auto& list = ctx.engineManager.engines();
            int at = ui_.engineList.index;
            if (at < static_cast<int>(list.size())) {
                std::string id = list[at].id;
                std::string error;
                if (!ctx.engineManager.queryOptions(id, error)) { ctx.statusMessage = error; return; }
                ui_.openEngineId = id;
                ui_.pane = EngineSettingsPane::OptionList;
                ui_.optionList.index = 0;
            }
            return;
        }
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

    EngineInfo* engine = ctx.engineManager.find(ui_.openEngineId);
    if (!engine) { ui_.pane = EngineSettingsPane::EngineList; return; }
    constexpr int kSpecialRows = 3;
    int rowCount = kSpecialRows + static_cast<int>(engine->options.size()) + 2;

    if (kp.key == Key::Escape) { ui_.pane = EngineSettingsPane::EngineList; return; }
    if (kp.key == Key::Up)   { ui_.optionList.move(-1, rowCount); return; }
    if (kp.key == Key::Down) { ui_.optionList.move(1, rowCount); return; }

    if (ui_.optionList.index < kSpecialRows) {
        EngineGameSettings gs = ctx.engineManager.gameSettings(engine->id);
        int row = ui_.optionList.index;
        bool left = (kp.key == Key::Left), right = (kp.key == Key::Right), enter = (kp.key == Key::Enter);
        if (!left && !right && !enter) return;
        if (row == 0) {
            if (enter) { int v = gs.depth; if (!promptNonNegativeInt(ctx, "Depth (0 = unlimited)", v)) return; gs.depth = v; }
            else gs.depth = std::max(0, gs.depth + (right ? 1 : -1));
        } else if (row == 1) {
            if (enter) { int v = gs.thinkTimeMs; if (!promptNonNegativeInt(ctx, "Think time in ms (0 = unlimited)", v)) return; gs.thinkTimeMs = v; }
            else gs.thinkTimeMs = std::max(0, gs.thinkTimeMs + (right ? 100 : -100));
        } else {
            gs.showInfo = !gs.showInfo;
        }
        ctx.engineManager.setGameSettings(engine->id, gs);
        return;
    }

    int idx = ui_.optionList.index - kSpecialRows;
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

void handleGameRulesKey(AppContext& ctx, const KeyPress& kp) {
    bool hasLegalMovesRow = (ctx.menu.modeSelection != GameMode::EvE);
    int itemCount = hasLegalMovesRow ? 6 : 5;

    if (kp.key == Key::Escape) { ctx.menu.subScreen = MenuSubScreen::ModeSelect; return; }
    if (kp.key == Key::Up)   { ctx.menu.gameRulesList.move(-1, itemCount); return; }
    if (kp.key == Key::Down) { ctx.menu.gameRulesList.move(1, itemCount); return; }
    if (kp.key != Key::Enter) return;

    int idx = ctx.menu.gameRulesList.index;
    if (!hasLegalMovesRow) idx += 1;

    switch (idx) {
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

void handleAboutKey(AppContext& ctx, const KeyPress& kp) {
    constexpr int viewport = 14;
    int maxScroll = std::max(0, static_cast<int>(content::aboutLines().size()) - viewport);

    if (kp.key == Key::Escape) {
        ctx.menu.subScreen = MenuSubScreen::None;
        ctx.menu.aboutAtLicenseLink = false;
        return;
    }
    if (ctx.menu.textAtExit) {
        if (kp.key == Key::Down) ctx.menu.textAtExit = false;
        else if (kp.key == Key::Enter) { ctx.menu.subScreen = MenuSubScreen::None; ctx.menu.aboutAtLicenseLink = false; }
        return;
    }
    if (ctx.menu.aboutAtLicenseLink) {
        if (kp.key == Key::Up) ctx.menu.aboutAtLicenseLink = false;
        else if (kp.key == Key::Enter) {
            ctx.menu.subScreen = MenuSubScreen::License;
            ctx.menu.textScrollTop = 0;
            ctx.menu.textAtExit = false;
        }
        return;
    }
    if (kp.key == Key::Up) {
        if (ctx.menu.textScrollTop <= 0) ctx.menu.textAtExit = true;
        else ctx.menu.textScrollTop--;
    } else if (kp.key == Key::Down) {
        if (ctx.menu.textScrollTop >= maxScroll) ctx.menu.aboutAtLicenseLink = true;
        else ctx.menu.textScrollTop++;
    }
}

void handleLicenseKey(AppContext& ctx, const KeyPress& kp, size_t lineCount) {
    constexpr int viewport = 14;
    int maxScroll = std::max(0, static_cast<int>(lineCount) - viewport);

    if (kp.key == Key::Escape) { ctx.menu.subScreen = MenuSubScreen::About; return; }
    if (ctx.menu.textAtExit) {
        if (kp.key == Key::Down) ctx.menu.textAtExit = false;
        else if (kp.key == Key::Enter) ctx.menu.subScreen = MenuSubScreen::About;
        return;
    }
    if (kp.key == Key::Up) {
        if (ctx.menu.textScrollTop <= 0) ctx.menu.textAtExit = true;
        else ctx.menu.textScrollTop--;
    } else if (kp.key == Key::Down) {
        ctx.menu.textScrollTop = std::min(ctx.menu.textScrollTop + 1, maxScroll);
    }
}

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
    if (gameOver) ctx.gameMenu.focused = true;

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
        case 3:

            ctx.state = AppState::MainMenu;
            ctx.menu.subScreen = MenuSubScreen::ModeSelect;
            ctx.editorPalette = EditorPalette{};
            ctx.statusMessage = "Position saved. Press Play when ready.";
            break;
        case 4:
            ctx.editorCastling.active = true;
            ctx.editorCastling.list.index = 0;
            break;
        case 5:
            router.tryHandle("/exit", ctx, outcome);
            ctx.statusMessage = outcome.message;
            ctx.editorPalette = EditorPalette{};
            break;
    }
}

std::string promptLine(AppContext& ctx, const std::string& prompt, bool& cancelled) {
    ctx.menu.themeEditingField = true;
    ui::BoardHighlights noHighlights; Board dummy;
    ui::renderFrame(ctx, dummy, noHighlights);
    std::cout << " " << prompt << ": " << std::flush;
    input::LineInput line = input::readLine();
    ctx.menu.themeEditingField = false;
    cancelled = line.cancelled || line.text.empty();
    return line.text;
}

void rebuildAnalysisAfterStep(AppContext& ctx) {
    ctx.analysisHintFrom.reset();
    ctx.analysisHintTo.reset();
    ctx.analysisInfoLines.clear();
}

void analysisBack(AppContext& ctx) {
    if (ctx.analysisHistory.empty()) return;
    HistoryEntry entry = ctx.analysisHistory.back();
    ctx.analysisHistory.pop_back();
    ctx.analysisBoard.unmakeMove(entry.undo);
    ctx.analysisRedo.push_back(entry);
    rebuildAnalysisAfterStep(ctx);
}

void analysisForward(AppContext& ctx) {
    if (ctx.analysisRedo.empty()) return;
    HistoryEntry entry = ctx.analysisRedo.back();
    ctx.analysisRedo.pop_back();
    UndoInfo undo;
    ctx.analysisBoard.makeMove(entry.move, undo);
    ctx.analysisHistory.push_back(HistoryEntry{entry.move, entry.san, entry.movedBy, undo});
    rebuildAnalysisAfterStep(ctx);
}

void loadIntoAnalysis(AppContext& ctx, CommandRouter& router, bool isFen) {
    bool cancelled = false;
    std::string text = promptLine(ctx, isFen ? "FEN" : "Moves (SAN, e.g. e4 e5 Nf3)", cancelled);
    if (cancelled) return;
    CommandOutcome outcome;
    if (ctx.state != AppState::InAnalysis) router.tryHandle("/a", ctx, outcome);
    router.tryHandle(std::string(isFen ? "/ifen " : "/isan ") + text, ctx, outcome);
    ctx.statusMessage = outcome.message;
}

void handleAnalysisSetupKey(AppContext& ctx, CommandRouter& router, const KeyPress& kp) {
    if (kp.key == Key::Escape) { ctx.menu.subScreen = MenuSubScreen::None; return; }
    if (kp.key == Key::Up)   { ctx.menu.analysisSetupList.move(-1, 4); return; }
    if (kp.key == Key::Down) { ctx.menu.analysisSetupList.move(1, 4); return; }
    if (kp.key != Key::Enter) return;
    CommandOutcome outcome;
    switch (ctx.menu.analysisSetupList.index) {
        case 0:
            router.tryHandle("/a", ctx, outcome);
            ctx.statusMessage = outcome.message;
            ctx.menu.subScreen = MenuSubScreen::None;
            break;
        case 1:
        case 2: {
            bool isFen = (ctx.menu.analysisSetupList.index == 1);
            loadIntoAnalysis(ctx, router, isFen);
            if (ctx.state == AppState::InAnalysis) ctx.menu.subScreen = MenuSubScreen::None;
            break;
        }
        case 3: ctx.menu.subScreen = MenuSubScreen::None; break;
    }
}

void handleAnalysisKey(AppContext& ctx, CommandRouter& router, const KeyPress& kp) {
    if (ctx.analysisMenuFocused) {
        std::vector<std::string> labels = analysisActionLabels(ctx);
        int itemCount = static_cast<int>(labels.size());
        ctx.analysisList.index = std::min(ctx.analysisList.index, itemCount - 1);
        if (kp.key == Key::Up)   { ctx.analysisList.move(-1, itemCount); return; }
        if (kp.key == Key::Down) { ctx.analysisList.move(1, itemCount); return; }
        if (kp.key == Key::Left || kp.key == Key::Escape) { ctx.analysisMenuFocused = false; return; }
        if (kp.key != Key::Enter) return;

        const std::string item = labels[ctx.analysisList.index];
        CommandOutcome outcome;
        if (item == "Back") {
            analysisBack(ctx);
        } else if (item == "Forward") {
            analysisForward(ctx);
        } else if (item == "Evaluate") {
            router.tryHandle("/eval", ctx, outcome);
            ctx.statusMessage = outcome.message;
        } else if (item == "Load FEN") {
            loadIntoAnalysis(ctx, router, true);
        } else if (item == "Load SAN") {
            loadIntoAnalysis(ctx, router, false);
        } else if (item == "Exit") {
            router.tryHandle("/exit", ctx, outcome);
            ctx.statusMessage = outcome.message;
            ctx.analysisMenuFocused = false;
        }
        ctx.analysisList.index = std::min(ctx.analysisList.index, static_cast<int>(analysisActionLabels(ctx).size()) - 1);
        return;
    }
    if (kp.key == Key::Right && fileOf(ctx.cursorSquare) == 7) { ctx.analysisMenuFocused = true; return; }
    if (kp.key == Key::Up || kp.key == Key::Down || kp.key == Key::Left || kp.key == Key::Right) {
        ctx.cursorSquare = moveCursor(ctx.cursorSquare, kp.key, ctx.whiteAtBottom);
        return;
    }
}

}

int main(int argc, char** argv) {
    AppContext ctx;
    CommandRouter router;
    loadSettings(ctx.settings);
    ctx.engineManager.init(argc > 0 ? argv[0] : "");
    loadEngineLimits(ctx.engineDepthLimit, ctx.engineThinkTimeMs);

    {
    ScreenGuard screenGuard;
    input::RawModeGuard rawGuard;

    bool needRedraw = true;
    std::string stickyStatus;
    std::chrono::steady_clock::time_point stickyUntil;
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

        pumpEngineTurn(ctx);

        if (ctx.hintFrom.has_value() && std::chrono::steady_clock::now() >= ctx.hintExpiresAt) {
            ctx.hintFrom.reset();
            ctx.hintTo.reset();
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
            highlights.hintFrom = ctx.hintFrom;
            highlights.hintTo = ctx.hintTo;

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
            highlights.hintFrom = ctx.analysisHintFrom;
            highlights.hintTo = ctx.analysisHintTo;
            if (!ctx.analysisMenuFocused) highlights.cursorSquare = ctx.cursorSquare;
        }

        bool inThemeScreen = (ctx.state == AppState::MainMenu && ctx.menu.subScreen == MenuSubScreen::Theme
                              && !ctx.menu.themeEditingField);
        if (inThemeScreen) tickThemePreview(ctx.menu.themePreview);

        {
            auto now = std::chrono::steady_clock::now();
            if (!ctx.statusMessage.empty()) {
                stickyStatus = ctx.statusMessage;
                stickyUntil = now + std::chrono::seconds(4);
            } else if (needRedraw) {
                stickyStatus.clear();
            } else if (!stickyStatus.empty() && now < stickyUntil) {
                ctx.statusMessage = stickyStatus;
            } else {
                stickyStatus.clear();
            }
        }

        std::string savedStatus = ctx.statusMessage;
        if (savedStatus.empty()) savedStatus = autoStatusLine(ctx, ctx.board, inCheck);
        ctx.statusMessage = savedStatus;
        if (needRedraw) { ui::invalidateFrame(); needRedraw = false; }
        ui::renderFrame(ctx, activeBoard, highlights);
        ctx.statusMessage.clear();

        bool engineTurnActive = false;
        if (ctx.state == AppState::InGame && ctx.currentGameMode != GameMode::PvP
            && ctx.result == GameResult::ONGOING) {
            Color mover = ctx.board.sideToMove();
            engineTurnActive = (mover == Color::WHITE) ? (ctx.gameEngineWhite != nullptr)
                                                        : (ctx.gameEngineBlack != nullptr);
        }
        bool hintActive = ctx.hintFrom.has_value();
        KeyPress kp = input::readKey((inThemeScreen || engineTurnActive || hintActive) ? 30 : -1, ctx.chatOpen);
        if (kp.key == Key::Timeout) continue;
        if (kp.key == Key::None) { ctx.quitRequested = true; break; }
        needRedraw = true;

        if (ctx.chatOpen) {
            if (kp.key == Key::Escape || kp.key == Key::CtrlC) {
                ctx.chatOpen = false;
                ctx.chatBuffer.clear();
            } else if (kp.key == Key::Enter) {
                std::string typed = ctx.chatBuffer;
                ctx.chatOpen = false;
                ctx.chatBuffer.clear();
                if (!typed.empty()) ctx.statusMessage = processTypedLine(ctx, router, legalMoves, typed);
            } else if (kp.key == Key::Char) {
                if (kp.ch == 0x7F || kp.ch == 0x08) {
                    if (!ctx.chatBuffer.empty()) ctx.chatBuffer.pop_back();
                } else if (std::isprint(static_cast<unsigned char>(kp.ch))) {
                    ctx.chatBuffer += kp.ch;
                }
            }
            continue;
        }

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
                case MenuSubScreen::About:      handleAboutKey(ctx, kp); break;
                case MenuSubScreen::AnalysisSetup: handleAnalysisSetupKey(ctx, router, kp); break;
                case MenuSubScreen::License:    handleLicenseKey(ctx, kp, content::loadLicenseLines(ctx.engineManager.exeDirectory()).size()); break;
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
