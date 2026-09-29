// app_state.hpp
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
#include "color_theme.hpp"

namespace chess {

enum class AppState {
    MainMenu,
    InGame,
    InEditor,
    InAnalysis,
    InPuzzle
};

inline std::string appStateName(AppState s) {
    switch (s) {
        case AppState::MainMenu:   return "Main Menu";
        case AppState::InGame:     return "In Game";
        case AppState::InEditor:   return "Editor";
        case AppState::InAnalysis: return "Analysis";
        case AppState::InPuzzle:   return "Puzzles";
    }
    return "Unknown";
}

struct GameRules {

    bool showLegalMoves = true;

    bool showAllLegalMoves = false;

    bool fiftyMoveRule = true;

    bool threefoldRepetition = true;

    // PvP / PvE only (EvE never shows Hint/Undo/Redo regardless of these).
    bool hintsEnabled = true;
    bool undoRedoEnabled = true;
};

struct Settings {
    ui::Theme theme;
    bool useUnicodePieces = true;
};

}
