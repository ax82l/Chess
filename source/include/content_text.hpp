// content_text.hpp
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
        "  T opens the command line; type a slash command or a",
        "  plain move (like e4), then Enter. It stays open for",
        "  more input — press Escape when you're done with it.",
        "",
        "PLAYING A GAME",
        "  New Game -> pick a mode (PvP is fully playable; PvE/EvE",
        "  need an imported engine, not wired in yet) -> Play.",
        "  On the board: Enter picks up a piece, move to a",
        "  destination and Enter again plays it. Escape cancels",
        "  a pick-up. Captures you can legally make are bracketed,",
        "  e.g. [♟]. Promotions currently default to a Queen.",
        "  Undo/Redo, Resign, Draw, and New game live in the panel",
        "  to the right — move the cursor off the board's right",
        "  edge to reach them. Redo only appears right after an",
        "  Undo, and disappears once you play a new move.",
        "",
        "THE EDITOR",
        "  New Game -> Edit board. Move onto the board, then off",
        "  its bottom edge to reach the piece palette: pick a",
        "  piece, place it with Enter. Trash removes a piece,",
        "  Clear All empties the board, Import FEN pastes a FEN",
        "  string, Save keeps your position and returns you to",
        "  the New Game menu (Play starts from it whenever).",
        "",
        "ANALYSIS",
        "  From the main menu (blank start) or after a finished",
        "  game (carries that game's moves in for review). Exit",
        "  is reachable the same way as the in-game panel.",
        "",
        "THEME",
        "  Square colors, piece colors, piece shape, and board",
        "  coordinates are all customizable, with a live preview",
        "  (an auto-playing, randomly generated position). Changes",
        "  autosave — there's no separate save step.",
        "",
        "GAME RULES",
        "  Show legal moves, show all legal moves, and the fifty-",
        "  move rule. Unlike Theme, these save/load only when you",
        "  ask to, in the Game Rules screen itself.",
        "",
        "SLASH COMMANDS  (press T, then type one of these)",
        "  /n              Start/restart a game from the editor",
        "                  position (standard unless edited).",
        "  /r              Resign.",
        "  /d              Offer a draw (other side answers y/n).",
        "  /fen            Show the current position's FEN.",
        "  /e <fen>        Load a FEN into the editor.",
        "  /ifen <fen>     Import a FEN into editor/analysis.",
        "  /san            Show the move list.",
        "  /isan <moves>   Play SAN moves onto the analysis",
        "                  position, e.g. /isan e4 e5 Nf3.",
        "  /gm <rule> <v>  Set a game rule from the command line:",
        "                  show_legal_moves, show_all_legal_moves,",
        "                  or fifty_move_rule, each true/false.",
        "  /theme s <light-hex> <dark-hex>",
        "  /theme p <white-hex> <black-hex>",
        "  /theme p shape <normal|letter|blindfold>",
        "  /theme showcoordinates <true|false>",
        "  /s              Open Engine Settings from anywhere.",
        "  /a              Start/open Analysis.",
        "  /exit           Close a panel, or leave the current",
        "                  mode (quits from the main menu).",
        "  /help           List commands available right now.",
    };
}

inline std::vector<std::string> aboutLines() {
    return {
        "Chess by ax82l",
        "Version " + versionString(),
        "",
        "A terminal-based chess platform, built from the ground",
        "up rather than wrapped around an existing engine: its",
        "own legal move generator (checks, castling, en passant,",
        "promotion, the fifty-move rule, checkmate/stalemate),",
        "its own notation and move history, its own rendering.",
        "",
        "DESIGN",
        "  Keyboard-first: a cursor-driven interface for browsing",
        "  and playing, with a slash-command line (press T) as",
        "  the fast path once you know the app. Nothing here",
        "  needs a mouse or a GUI toolkit — it's meant to run",
        "  anywhere a terminal does.",
        "  Colors aren't a fixed palette — the whole theme is",
        "  mathematically derived from a few picks (square and",
        "  piece colors), so highlights, check indicators, and",
        "  legal-move markers always stay readable no matter",
        "  what you choose.",
        "",
        "WHAT YOU CAN DO",
        "  Play a full game of chess (PvP), edit a position from",
        "  scratch or via FEN, review a game move-by-move in",
        "  Analysis, and customize the board's entire look with",
        "  a live preview.",
        "",
        "WHERE IT'S HEADED",
        "  Importing real UCI engines (Stockfish and others) for",
        "  play, live evaluation, and hints — the groundwork for",
        "  that (Engine Settings, the mate-search tooling behind",
        "  the Theme preview) is already being laid.",
        "",
        "Built one version at a time.",
    };
}

} // namespace chess::content
