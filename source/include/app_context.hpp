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
// Single shared bundle of state passed to every command and to the
// renderer. This is the "world" the whole app operates on.
#pragma once
#include <string>
#include <vector>
#include <optional>
#include <chrono>
#include "board.hpp"
#include "move.hpp"
#include "app_state.hpp"
#include "mate_finder.hpp"
#include "engine_manager.hpp"
#include "uci_engine.hpp"
#include <memory>

namespace chess {

struct HistoryEntry {
    Move move;
    std::string san;
    Color movedBy;
    // Snapshot needed to unmake this exact move (castling rights, en
    // passant square, halfmove clock) — what makes Undo an O(1) operation
    // instead of replaying the whole game from the start.
    UndoInfo undo;
};

enum class GameResult { ONGOING, WHITE_WINS, BLACK_WINS, DRAW };
enum class GameMode { PvP, PvE, EvE };
enum class MainMenuItem { NewGame, Analysis, Theme, Settings, Help, About, Exit };

// Which sub-screen of the main menu is currently showing. Mutually
// exclusive by construction (only one is ever "active" at a time), which
// is why this replaces a pile of separate booleans.
// Engine Settings used to be one of these (MenuSubScreen::Settings); it's
// now the global overlay below (EngineSettingsOverlay) so /s can open it
// from anywhere, not just from the main menu.
enum class MenuSubScreen { None, ModeSelect, Theme, GameRules, Help, About };

// A generic vertical cursor list (Up/Down + wraparound), reused for
// Settings, the Theme field list, the Game Rules list, and the in-game
// Resign/Draw/New game action list — one small struct instead of bespoke
// index bookkeeping in four different places.
struct CursorList {
    int index = 0;
    void move(int delta, int count) {
        if (count <= 0) return;
        index = ((index + delta) % count + count) % count;
    }
};

// Drives the Theme screen's live "random mate-in-1" demo board: every
// cycle, a fresh legal mate-in-1 is generated and played out completely on
// its own (the player never interacts with it) so the person configuring
// colors/highlights can see exactly what a check + last-move highlight
// looks like. Two phases per cycle: show the position just BEFORE the
// mating move for a beat, then show it delivered (with highlights) for the
// rest of the cycle.
struct ThemePreviewState {
    bool initialized = false;
    bool showingAfter = false;
    std::chrono::steady_clock::time_point phaseStart;
    Board beforeBoard;
    Board afterBoard;
    Square moveFrom = NO_SQUARE;
    Square moveTo = NO_SQUARE;
    Square checkedKingSquare = NO_SQUARE;

    static constexpr int kRevealAfterMs = 1600;  // "before" position holds this long
    static constexpr int kCycleMs = 4000;         // then the whole cycle restarts

    void reset() { initialized = false; }
};

struct MenuNavState {
    MainMenuItem rootSelection = MainMenuItem::NewGame;
    MenuSubScreen subScreen = MenuSubScreen::None;

    // ModeSelect (New Game -> PvP/PvE/EvE + contextual bottom bar)
    GameMode modeSelection = GameMode::PvP;
    int modeBarIndex = -1; // -1 = focus on the mode row itself

    // Theme screen
    CursorList themeList;
    bool themeEditingField = false; // true while typing a hex value for the focused field
    ThemePreviewState themePreview;

    // Game Rules screen
    CursorList gameRulesList;

    // Help / About: a fixed "Exit" pinned above the scrollable text.
    bool textAtExit = false;
    int textScrollTop = 0;
};

// Which of the two lists the Engine Settings overlay is currently showing:
// the list of discovered engines, or (once one is opened) that engine's
// UCI options.
enum class EngineSettingsPane { EngineList, OptionList };

// The Engine Settings screen, opened by /s (or the main menu item) on top
// of whatever's already showing — see AppContext::settingsOpen, which is
// the real global-overlay flag app_state.hpp describes. /s refuses to
// open it during an actual PvE/EvE engine game.
struct EngineSettingsOverlay {
    EngineSettingsPane pane = EngineSettingsPane::EngineList;
    CursorList engineList;      // index into EngineManager::engines(), + trailing "Rescan"/"Exit" rows
    CursorList optionList;      // index into the open engine's options, + trailing "Set as default"/"Back" rows
    std::string openEngineId;   // which engine's options optionList is browsing (pane == OptionList)

    // When opened from the New Game screen to pick a PvE/EvE opponent
    // (rather than from /s to edit options), Enter on an engine row
    // assigns it to this slot and closes the overlay instead of opening
    // that engine's option list.
    enum class PickTarget { None, PveOpponent, EveWhite, EveBlack };
    PickTarget pickTarget = PickTarget::None;
};

// A Yes/No confirmation, reused for the draw offer and for "Clear board?"
// in the editor.
enum class ConfirmPurpose { None, DrawOffer, ClearBoard };
struct ConfirmDialog {
    ConfirmPurpose purpose = ConfirmPurpose::None;
    std::string prompt;
    int index = 0; // 0 = Yes, 1 = No
    bool active() const { return purpose != ConfirmPurpose::None; }
};

// In-game action list (Undo/Redo/Resign/Draw/New game/Exit), focused by
// moving the board cursor off the right edge. Which items appear (and
// therefore what each index means) is dynamic — see gameActionLabels()
// near the end of this file, which is the single source of truth both the
// renderer and the input handler build their index off of, so they can
// never disagree.
struct GameActionMenu {
    bool focused = false;
    CursorList list;
};

// Editor's piece palette (place/trash/clear/import), focused by moving the
// board cursor off the bottom edge.
struct EditorPalette {
    bool focused = false;
    int row = 0;    // 0 = white pieces, 1 = black pieces, 2 = actions
    int col = 0;
    std::optional<Piece> armedPiece; // piece about to be placed on Enter
    std::optional<Square> armedFromBoardSquare; // set if picked up from the board itself, not the palette
    bool trashArmed = false;         // Enter on the board deletes instead
};

// Editor's castling-rights toggle sub-screen (reached from the palette's
// action row). These are raw FEN-style permission flags, not tied to a
// rook actually sitting in a corner — see Board::setCastleRight*.
struct EditorCastlingScreen {
    bool active = false;
    CursorList list; // 0=White O-O, 1=White O-O-O, 2=Black O-O, 3=Black O-O-O, 4=Exit
};

// The command line, opened by pressing T. Renders on top of whatever
// screen is already showing (board, menu, ...) with a "> " prompt, instead
// of replacing it — so you can still see the board while typing moves.
// Closed by Escape (or Ctrl+C on an empty line).

struct AppContext {
    AppState state = AppState::MainMenu;
    // True while the Engine Settings overlay (see EngineSettingsOverlay)
    // is showing on top of whatever `state` is. Nothing else about
    // `state`/`menu` changes while it's open, so closing it (via /exit or
    // Escape) drops the person back exactly where they were.
    bool settingsOpen = false;

    EngineManager engineManager;
    EngineSettingsOverlay engineSettingsUi;
    // The one engine process currently kept alive for /sendraw (and, once
    // hints/PvE/EvE search calls exist, for those too) — lazily launched
    // on first use, reused across commands, relaunched automatically the
    // next time it's needed if it disconnects for any reason.
    std::unique_ptr<UciEngine> activeEngineSession;

    Board board;
    std::vector<HistoryEntry> history;
    // Moves popped off `history` by Undo, in order, so Redo can re-apply
    // them. Cleared the moment a *new* move is played after an Undo (not
    // itself a redo) — see commitMove() in main.cpp.
    std::vector<HistoryEntry> redoStack;
    GameResult result = GameResult::ONGOING;
    std::string resultReason;
    bool whiteAtBottom = true;
    bool autoFlipForMover = false; // "Flip board" in PvP: board orientation follows whose turn it is
    GameMode currentGameMode = GameMode::PvP;

    // PvE/EvE engine assignment, chosen from the New Game screen. Empty
    // string = not chosen yet. In PvE, `pveHumanIsWhite` decides which of
    // gameEngineWhite/gameEngineBlack actually gets used.
    std::string pveEngineId;
    bool pveHumanIsWhite = true;
    std::string eveWhiteEngineId;
    std::string eveBlackEngineId;
    // The live sessions for the game in progress — null on whichever side
    // is human-controlled. Launched when "Play" starts a PvE/EvE game,
    // torn down when the game ends or a new one starts.
    std::unique_ptr<UciEngine> gameEngineWhite;
    std::unique_ptr<UciEngine> gameEngineBlack;

    GameRules rules;
    Settings settings;
    MenuNavState menu;
    bool chatOpen = false;
    ConfirmDialog confirm;

    Square cursorSquare = 4;
    std::optional<Square> selectedSquare;
    GameActionMenu gameMenu;

    Board editorBoard;
    EditorPalette editorPalette;
    EditorCastlingScreen editorCastling;

    // True once an analysis engine is actually selected — always false
    // until engine import exists. Gates the eval/depth panel's visibility.
    bool analysisEngineSelected = false;

    Board analysisBoard;
    std::vector<HistoryEntry> analysisHistory;
    // Analysis has just one cursor-reachable action for now (Exit), focused
    // the same way as the Game/Editor side panels (move the board cursor
    // off the right edge).
    bool analysisMenuFocused = false;

    // Always a single line — longer text only ever appears in Help/About
    // or inside the chat log.
    std::string statusMessage;

    bool quitRequested = false;
};

// Builds the current in-game action list in order. Undo appears whenever
// there's a move to take back; Redo appears only right after an Undo (and
// disappears again the moment a fresh move is played — see commitMove() in
// main.cpp, which clears redoStack). Resign/Draw only make sense mid-game;
// once the game is over they're replaced by Exit.
inline std::vector<std::string> gameActionLabels(const AppContext& ctx) {
    std::vector<std::string> labels;
    if (!ctx.history.empty()) labels.push_back("Undo");
    if (!ctx.redoStack.empty()) labels.push_back("Redo");
    if (ctx.result == GameResult::ONGOING) {
        labels.push_back("Resign");
        labels.push_back("Draw");
    }
    labels.push_back("New game");
    if (ctx.result != GameResult::ONGOING) labels.push_back("Exit");
    return labels;
}

} // namespace chess
