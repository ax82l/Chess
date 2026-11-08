// app_context.hpp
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
#pragma once
#include <string>
#include <vector>
#include <map>
#include <optional>
#include <chrono>
#include <utility>
#include "board.hpp"
#include "move.hpp"
#include "app_state.hpp"
#include "engine_manager.hpp"
#include "uci_engine.hpp"
#include "time_control.hpp"
#include "puzzle_app.hpp"
#include <memory>

namespace chess {

struct HistoryEntry {
    Move move;
    std::string san;
    Color movedBy;

    UndoInfo undo;
    ClockSnapshot clockBefore;
};

enum class PendingSearchKind { None, Hint, Eval };
enum class PendingEngineRole { None, GameWhite, GameBlack, Default, Analysis };

struct PendingSearch {
    PendingSearchKind kind = PendingSearchKind::None;
    PendingEngineRole role = PendingEngineRole::None;
    uint64_t serial = 0;
    std::string fen;
    std::chrono::steady_clock::time_point stopAt{};
    std::chrono::steady_clock::time_point giveUpAt{};
    bool stopSent = false;
    bool clockPaused = false;

    bool active() const { return kind != PendingSearchKind::None; }
};

enum class GameResult { ONGOING, WHITE_WINS, BLACK_WINS, DRAW };
constexpr int TEXT_PAGE_VIEWPORT = 22;

enum class GameMode { PvP, PvE, EvE };
enum class MainMenuItem { NewGame, Analysis, Puzzles, Theme, Settings, Help, About, Exit };

enum class MenuSubScreen { None, ModeSelect, Theme, GameRules, Help, About, License, AnalysisSetup, TimeControl, PuzzleSetup, PuzzleStats };

struct CursorList {
    int index = 0;
    void move(int delta, int count) {
        if (count <= 0) return;
        index = ((index + delta) % count + count) % count;
    }
};

struct ThemePreviewState {
    bool initialized = false;
    bool showingAfter = false;
    std::chrono::steady_clock::time_point phaseStart;
    Board beforeBoard;
    Board afterBoard;
    Square moveFrom = NO_SQUARE;
    Square moveTo = NO_SQUARE;
    Square checkedKingSquare = NO_SQUARE;

    static constexpr int kRevealAfterMs = 1600;
    static constexpr int kCycleMs = 4000;

    void reset() { initialized = false; }
};

struct MenuNavState {
    MainMenuItem rootSelection = MainMenuItem::NewGame;
    MenuSubScreen subScreen = MenuSubScreen::None;

    GameMode modeSelection = GameMode::PvP;
    int modeBarIndex = -1;

    CursorList themeList;
    bool themeEditingField = false;
    ThemePreviewState themePreview;

    CursorList gameRulesList;

    bool textAtExit = false;
    int textScrollTop = 0;

    bool aboutAtLicenseLink = false;
    CursorList analysisSetupList;
    CursorList timeControlList;
};

enum class EngineSettingsPane { EngineList, OptionList };

struct EngineSettingsOverlay {
    EngineSettingsPane pane = EngineSettingsPane::EngineList;
    CursorList engineList;
    CursorList optionList;
    std::string openEngineId;

    enum class PickTarget { None, PveOpponent, EveWhite, EveBlack, Analysis };
    PickTarget pickTarget = PickTarget::None;
};

enum class ConfirmPurpose { None, DrawOffer, ClearBoard, ResetBoard, ResetPuzzles };
struct ConfirmDialog {
    ConfirmPurpose purpose = ConfirmPurpose::None;
    std::string prompt;
    int index = 0;
    bool active() const { return purpose != ConfirmPurpose::None; }
};

// Shown when a cursor-driven move reaches the last rank with a pawn.
// Typed SAN (e8=R) never opens it: the piece is already explicit.
struct PromotionPicker {
    bool active = false;
    bool inAnalysis = false;
    bool inPuzzle = false;
    Square from = NO_SQUARE;
    Square to = NO_SQUARE;
    std::vector<PieceType> options;
    int index = 0;
};

struct GameActionMenu {
    bool focused = false;
    CursorList list;
};

struct EditorPalette {
    bool focused = false;
    int row = 0;
    int col = 0;
    std::optional<Piece> armedPiece;
    std::optional<Square> armedFromBoardSquare;
    std::optional<std::pair<int, int>> armedFromPaletteCell;
    bool trashArmed = false;
};

struct EditorCastlingScreen {
    bool active = false;
    CursorList list;
};

struct DebugState {
    bool panel = false;
    int logLines = 5;
    static constexpr int kMinLogLines = 1;
    static constexpr int kMaxLogLines = 30;
};

struct AppContext {
    AppState state = AppState::MainMenu;

    DebugState debug;

    bool settingsOpen = false;

    EngineManager engineManager;
    EngineSettingsOverlay engineSettingsUi;

    std::unique_ptr<UciEngine> activeEngineSession;

    Board board;
    std::vector<HistoryEntry> history;

    std::vector<HistoryEntry> redoStack;
    GameResult result = GameResult::ONGOING;
    std::string resultReason;
    bool whiteAtBottom = true;
    bool autoFlipForMover = false;
    GameMode currentGameMode = GameMode::PvP;

    std::string pveEngineId;
    bool pveHumanIsWhite = true;
    std::string eveWhiteEngineId;
    std::string eveBlackEngineId;

    std::unique_ptr<UciEngine> gameEngineWhite;
    std::unique_ptr<UciEngine> gameEngineBlack;

    std::vector<std::string> repetitionKeys;

    std::string gameStartFen;
    uint64_t boardGeneration = 0;
    uint64_t engineSearchGeneration = 0;
    PendingSearch pending;

    TimeControlConfig timeControl;
    GameClock clock;

    std::optional<Square> analysisHintFrom;
    std::optional<Square> analysisHintTo;
    std::optional<Square> hintFrom;
    std::optional<Square> hintTo;
    std::chrono::steady_clock::time_point hintExpiresAt;

    GameRules rules;
    Settings settings;
    MenuNavState menu;
    bool chatOpen = false;
    std::string chatBuffer;
    ConfirmDialog confirm;
    PromotionPicker promotion;

    Square cursorSquare = 4;
    std::optional<Square> selectedSquare;
    GameActionMenu gameMenu;

    Board editorBoard;
    EditorPalette editorPalette;
    EditorCastlingScreen editorCastling;

    std::string analysisEngineId;
    std::unique_ptr<UciEngine> analysisEngineSession;

    Board analysisBoard;
    std::vector<HistoryEntry> analysisHistory;

    bool analysisMenuFocused = false;
    CursorList analysisList;
    std::vector<HistoryEntry> analysisRedo;
    std::vector<std::string> analysisInfoLines;
    std::map<size_t, std::vector<std::string>> analysisEvalCache;

    puzzle::PuzzleApp puzzle;

    std::string statusMessage;

    bool quitRequested = false;
};

enum class GameRuleRow { ShowLegalMoves, ShowAllLegalMoves, FiftyMove, Threefold, Hints, UndoRedo, Save, Load, Exit };

inline std::vector<GameRuleRow> gameRulesRows(GameMode mode) {
    std::vector<GameRuleRow> rows;
    bool isEvE = (mode == GameMode::EvE);
    if (!isEvE) rows.push_back(GameRuleRow::ShowLegalMoves);
    rows.push_back(GameRuleRow::ShowAllLegalMoves);
    rows.push_back(GameRuleRow::FiftyMove);
    rows.push_back(GameRuleRow::Threefold);
    if (!isEvE) {
        rows.push_back(GameRuleRow::Hints);
        rows.push_back(GameRuleRow::UndoRedo);
    }
    rows.push_back(GameRuleRow::Save);
    rows.push_back(GameRuleRow::Load);
    rows.push_back(GameRuleRow::Exit);
    return rows;
}

enum class ModeBarRow {
    Play, GameRules, TimeControl, EditBoard, FlipBoard,
    ChooseEngine, PlayAs, WhiteEngine, BlackEngine, Exit
};

inline std::vector<ModeBarRow> modeBarRows(GameMode mode) {
    std::vector<ModeBarRow> rows = {ModeBarRow::Play, ModeBarRow::GameRules, ModeBarRow::TimeControl, ModeBarRow::EditBoard};
    if (mode == GameMode::PvP) rows.push_back(ModeBarRow::FlipBoard);
    if (mode == GameMode::PvE) {
        rows.push_back(ModeBarRow::ChooseEngine);
        rows.push_back(ModeBarRow::PlayAs);
    }
    if (mode == GameMode::EvE) {
        rows.push_back(ModeBarRow::WhiteEngine);
        rows.push_back(ModeBarRow::BlackEngine);
    }
    rows.push_back(ModeBarRow::Exit);
    return rows;
}

inline std::vector<std::string> analysisActionLabels(const AppContext& ctx) {
    std::vector<std::string> labels;
    if (!ctx.analysisHistory.empty()) labels.push_back("Back");
    if (!ctx.analysisRedo.empty()) labels.push_back("Forward");
    labels.push_back("Evaluate");
    labels.push_back("Choose engine");
    labels.push_back("Load FEN");
    labels.push_back("Load SAN");
    labels.push_back("Exit");
    return labels;
}

inline std::vector<std::string> gameActionLabels(const AppContext& ctx) {
    std::vector<std::string> labels;
    bool isEvE = (ctx.currentGameMode == GameMode::EvE);
    bool isPvE = (ctx.currentGameMode == GameMode::PvE);
    bool isPvP = (ctx.currentGameMode == GameMode::PvP);
    bool undoRedoAllowed = !isEvE && ctx.rules.undoRedoEnabled;
    bool hintAllowed = !isEvE && ctx.rules.hintsEnabled;
    if (undoRedoAllowed && !ctx.history.empty()) labels.push_back("Undo");
    if (undoRedoAllowed && !ctx.redoStack.empty()) labels.push_back("Redo");
    if (ctx.result == GameResult::ONGOING) {
        if (hintAllowed) labels.push_back("Hint");
        if (!isPvP) labels.push_back("Stop");
        if (!isEvE) labels.push_back("Resign");
        if (isPvP) labels.push_back("Draw");
    }
    (void)isPvE;
    labels.push_back("New game");
    if (ctx.result != GameResult::ONGOING || isEvE) labels.push_back("Exit");
    return labels;
}

}
