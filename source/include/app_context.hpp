// app_context.hpp
// Chess by ax82l
//
// Single shared bundle of state passed to every command and to the
// renderer. This is the "world" the whole app operates on.
#pragma once
#include <string>
#include <vector>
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

struct AppContext {
    AppState state = AppState::MainMenu;
    bool settingsOpen = false; // overlay flag; independent of `state`

    Board board;
    std::vector<HistoryEntry> history;
    GameResult result = GameResult::ONGOING;
    std::string resultReason; // e.g. "checkmate", "resignation", "stalemate"

    GameRules rules;
    Settings settings;

    // Editor mode's currently loaded/previewed position (separate from the
    // live game board so opening the editor never disturbs an ongoing game).
    Board editorBoard;
    // Moves applied on top of the editor's starting FEN via /san, kept
    // separate from `history` (the live game's move list).
    std::vector<HistoryEntry> editorHistory;

    // Last status/error line shown under the board (set by command handlers).
    std::string statusMessage;

    // Set to true by /exit (from MainMenu) to end the program loop.
    bool quitRequested = false;
};

} // namespace chess
