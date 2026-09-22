// content_text.hpp
// Chess by ax82l
//
// All the Help/About prose lives here, deliberately separate from the
// rendering/navigation logic, so it's a one-file edit whenever the wording
// needs to change. Each line should be short enough to fit the terminal
// width (kept under ~60 characters) since these pages don't auto-wrap.
#pragma once
#include <string>
#include <vector>
#include "version.hpp"

namespace chess::content {

inline std::string versionString() {
    return std::to_string(CHESS_TUI_VERSION_MAJOR) + "." +
           std::to_string(CHESS_TUI_VERSION_MINOR) + "." +
           std::to_string(CHESS_TUI_VERSION_PATCH);
}

inline std::vector<std::string> helpLines() {
    return {
        "Chess by ax82l — Help",
        "",
        "NAVIGATION",
        "  Arrow keys move the cursor in menus and on the board.",
        "  Enter selects / picks up a piece / confirms.",
        "  Escape backs out of a sub-screen or cancels a selection.",
        "  T opens the command line; type a slash command (like",
        "    /theme) or a plain move (like e4), then Enter.",
        "    The command line stays open so you can type more —",
        "    press Escape when you're done with it.",
        "",
        "PLAYING A GAME",
        "  From the main menu, pick New Game, then choose a mode",
        "  (PvP is fully playable now; PvE/EvE need an imported",
        "  engine, which isn't wired in yet).",
        "  On the board: move the cursor to a piece and press",
        "  Enter to pick it up, move to a destination square and",
        "  press Enter again to play the move. Escape cancels a",
        "  pick-up. Pawn promotions currently default to a Queen.",
        "  Resign / Draw / New game live in the panel to the right",
        "  of the board — move the cursor off the board's edge to",
        "  reach them.",
        "",
        "THE EDITOR",
        "  Reachable from New Game -> Edit board. Move the cursor",
        "  onto the board, then off its bottom edge to reach the",
        "  piece palette. Pick a piece, then place it on the board",
        "  with Enter. Trash removes a piece, Clear All empties the",
        "  board, and Import FEN lets you paste a FEN string.",
        "",
        "ANALYSIS",
        "  Reachable from the main menu (blank start) or after a",
        "  finished game (Analysis carries the game's moves in for",
        "  review). Use /isan to add moves, /ifen to load a new",
        "  starting position.",
        "",
        "THEME",
        "  Square colors, piece colors, and piece shape (normal,",
        "  letter, or blindfold) are all customizable from the",
        "  Theme screen, with a live preview.",
        "",
        "This page scrolls with the arrow keys. Scroll all the",
        "way up to reach Exit.",
    };
}

inline std::vector<std::string> aboutLines() {
    return {
        "Chess by ax82l",
        "Version " + versionString(),
        "",
        "A terminal-based chess platform, built from the ground up:",
        "full legal move generation (checks, castling, en passant,",
        "promotion), a cursor-driven interface alongside a fast",
        "slash-command system, a fully derived color/theme engine,",
        "a position editor, and an analysis mode.",
        "",
        "Designed to eventually support importing external UCI",
        "engines (Stockfish and others) for engine-vs-engine and",
        "player-vs-engine play, live evaluation, and full game",
        "analysis — that groundwork is being laid version by",
        "version.",
        "",
        "Built together, one version at a time.",
        "",
        "This page scrolls with the arrow keys. Scroll all the",
        "way up to reach Exit.",
    };
}

} // namespace chess::content
