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
// The main application states. Settings is NOT one of these — it's a
// global overlay (see AppContext::settingsOpen) that can open on top of
// any state and returns you to exactly where you were.
#pragma once
#include <string>
#include "color_theme.hpp"

namespace chess {

enum class AppState {
    MainMenu,
    InGame,
    InEditor,     // currently: loads and previews a FEN position
    InAnalysis    // reserved for future PGN analysis mode
};

inline std::string appStateName(AppState s) {
    switch (s) {
        case AppState::MainMenu:   return "Main Menu";
        case AppState::InGame:     return "In Game";
        case AppState::InEditor:   return "Editor";
        case AppState::InAnalysis: return "Analysis";
    }
    return "Unknown";
}

// Per-session game rules, toggled via /gm. Kept as a flat struct so new
// rules are just new fields — no other system needs to change to add one.
struct GameRules {
    // NOTE (known scope limitation for v0.1.0): this is a single shared
    // flag rather than per-color. In hotseat PvP both players currently
    // share the same "show legal moves" setting. Per-player visibility
    // is a reasonable future addition once there's a reason to hide the
    // board between turns (e.g. a "pass the phone" privacy mode).
    bool showLegalMoves = false;
};

// Everything /theme and future /settings controls live here.
struct Settings {
    ui::Theme theme;
    bool useUnicodePieces = true;
};

} // namespace chess
