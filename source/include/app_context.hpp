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

    // Last status/error line shown under the board (set by command handlers).
    std::string statusMessage;

    // Set to true by /exit (from MainMenu) to end the program loop.
    bool quitRequested = false;
};

} // namespace chess
