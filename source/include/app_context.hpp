// app_context.hpp
// Chess by ax82l
//
// Single shared bundle of state passed to every command and to the
// renderer. This is the "world" the whole app operates on.
#pragma once
#include <string>
#include <vector>
#include <optional>
#include "board.hpp"
#include "move.hpp"
#include "app_state.hpp"

namespace chess {

// One completed move, kept for SAN move history (/san) and for last-move
// highlighting on the board.
struct HistoryEntry {
    Move move;
    std::string san;
    Color movedBy;
};

enum class GameResult { ONGOING, WHITE_WINS, BLACK_WINS, DRAW };

// Which top-level item is highlighted in the main menu, and (if the person
// drilled into "New Game") which game-mode sub-screen and contextual
// bottom-bar item is focused. Kept as plain fields rather than a class
// hierarchy to keep the navigation logic easy to follow in main.cpp.
enum class MainMenuItem { NewGame, Analysis, Theme, Settings, Help, About, Exit };
enum class GameMode { PvP, PvE, EvE };

struct MenuNavState {
    MainMenuItem rootSelection = MainMenuItem::NewGame;
    bool inModeSelect = false;      // true once "New Game" was entered
    GameMode modeSelection = GameMode::PvP;
    int bottomBarIndex = -1;        // -1 = focus is on the PvP/PvE/EvE row itself
};

struct AppContext {
    AppState state = AppState::MainMenu;
    bool settingsOpen = false; // overlay flag; independent of `state`

    Board board;
    std::vector<HistoryEntry> history;
    GameResult result = GameResult::ONGOING;
    std::string resultReason; // e.g. "checkmate", "resignation", "stalemate"
    bool whiteAtBottom = true; // toggled by "Flip board"

    GameRules rules;
    Settings settings;
    MenuNavState menu;

    // In-game piece cursor (arrow-key navigation) and pick-up selection.
    Square cursorSquare = 4; // e1-ish default; refined to a sane default on entering InGame
    std::optional<Square> selectedSquare; // set once a piece is "picked up"

    // Pending draw offer: after /d, we block normal input and wait for a
    // bare "y" or "n" from the other side before resuming play.
    bool drawOfferPending = false;

    // Editor mode's currently loaded/previewed position (separate from the
    // live game board so opening the editor never disturbs an ongoing game).
    Board editorBoard;

    // Analysis mode's position and move list — separate from both the live
    // game and the editor. /a from InGame carries the finished game's move
    // list in here for review; /a from the menu starts blank.
    Board analysisBoard;
    std::vector<HistoryEntry> analysisHistory;

    // Last status/error line shown under the board (set by command handlers).
    // Always a single line — longer help text is only ever shown via /help.
    std::string statusMessage;

    // Set to true by /exit (from MainMenu) to end the program loop.
    bool quitRequested = false;
};

} // namespace chess
