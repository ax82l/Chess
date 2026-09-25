// app_state.hpp
// Chess by ax82l
//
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

// Per-session game rules, toggled via /gm. Kept as a flat struct so new
// rules are just new fields — no other system needs to change to add one.
struct GameRules {
    // NOTE (known scope limitation): a single shared pair of flags rather
    // than per-color. In hotseat PvP both players share these settings.
    //
    // showLegalMoves: dots on the destinations of whichever piece is
    // currently picked up (selected). Independent of showAllLegalMoves.
    bool showLegalMoves = true;
    // showAllLegalMoves: dots on every legal destination for the side to
    // move, even with nothing picked up yet. This is the old (pre-0.2.2)
    // behavior of "showlegalmoves", split out under its own name.
    bool showAllLegalMoves = false;
    // fiftyMoveRule: when on, the game is automatically declared a draw
    // once the halfmove clock (moves since the last capture or pawn push)
    // reaches 100 (50 full moves for each side), per the standard chess rule.
    bool fiftyMoveRule = true;
};

// Everything /theme and future /settings controls live here.
struct Settings {
    ui::Theme theme;
    bool useUnicodePieces = true;
};

} // namespace chess
