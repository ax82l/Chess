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

struct HistoryEntry {
    Move move;
    std::string san;
    Color movedBy;
};

enum class GameResult { ONGOING, WHITE_WINS, BLACK_WINS, DRAW };
enum class GameMode { PvP, PvE, EvE };
enum class MainMenuItem { NewGame, Analysis, Theme, Settings, Help, About, Exit };

// Which sub-screen of the main menu is currently showing. Mutually
// exclusive by construction (only one is ever "active" at a time), which
// is why this replaces a pile of separate booleans.
enum class MenuSubScreen { None, ModeSelect, Theme, Settings, GameRules, Help, About };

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

struct MenuNavState {
    MainMenuItem rootSelection = MainMenuItem::NewGame;
    MenuSubScreen subScreen = MenuSubScreen::None;

    // ModeSelect (New Game -> PvP/PvE/EvE + contextual bottom bar)
    GameMode modeSelection = GameMode::PvP;
    int modeBarIndex = -1; // -1 = focus on the mode row itself

    // Theme screen
    CursorList themeList;
    bool themeEditingField = false; // true while typing a hex value for the focused field

    // Settings screen (placeholder items for now)
    CursorList settingsList;

    // Game Rules screen
    CursorList gameRulesList;

    // Help / About: a fixed "Exit" pinned above the scrollable text.
    bool textAtExit = false;
    int textScrollTop = 0;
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

// In-game Resign/Draw/New game action list, focused by moving the board
// cursor off the right edge.
struct GameActionMenu {
    bool focused = false;
    CursorList list; // 0=Resign, 1=Draw, 2=New game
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
    bool settingsOpen = false; // legacy overlay flag kept for command compatibility; menu.subScreen==Settings is the real UI now

    Board board;
    std::vector<HistoryEntry> history;
    GameResult result = GameResult::ONGOING;
    std::string resultReason;
    bool whiteAtBottom = true;
    bool autoFlipForMover = false; // "Flip board" in PvP: board orientation follows whose turn it is
    GameMode currentGameMode = GameMode::PvP;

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

    // Always a single line — longer text only ever appears in Help/About
    // or inside the chat log.
    std::string statusMessage;

    bool quitRequested = false;
};

} // namespace chess
