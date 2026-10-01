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
#pragma once
#include <string>
#include <vector>
#include "version.hpp"

namespace chess::content {

inline std::string versionString() {
    return std::to_string(CHESS_TUI_VERSION_MAJOR) + "." +
           std::to_string(CHESS_TUI_VERSION_MINOR) + "." +
           std::to_string(CHESS_TUI_VERSION_PATCH) + CHESS_TUI_VERSION_SUFFIX;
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
        "  New Game -> pick a mode (PvP, PvE or EvE; PvE/EvE need",
        "  an imported UCI engine) -> Play.",
        "  On the board: Enter picks up a piece, move to a",
        "  destination and Enter again plays it. Escape cancels",
        "  a pick-up. Captures you can legally make are bracketed,",
        "  e.g. [♟]. A pawn reaching the last rank opens a picker",
        "  (Queen/Rook/Bishop/Knight) you must answer; typed SAN",
        "  like e8=R skips it.",
        "  Undo/Redo, Resign, Draw, and New game live in the panel",
        "  to the right — move the cursor off the board's right",
        "  edge to reach them. Redo only appears right after an",
        "  Undo, and disappears once you play a new move.",
        "  While an engine is thinking for the other side (PvE) or",
        "  in EvE, the board is locked: no piece can be moved from",
        "  the keyboard or the command line.",
        "",
        "TIME CONTROL",
        "  New Game -> Time control. Unlimited (no clock), or Timed:",
        "  Bullet 1+0 / 2+1, Blitz 3+0 / 3+2 / 5+0 / 5+3, Rapid",
        "  10+0 / 10+5 / 15+10, or Custom minutes + increment",
        "  seconds (any number). White and Black can each get a",
        "  different setting. When a clock hits zero that side",
        "  loses on time. Works in PvP, PvE and EvE; engines get",
        "  wtime/btime (and winc/binc) in their go command.",
        "",
        "THE EDITOR",
        "  New Game -> Edit board. Move onto the board, then off",
        "  its bottom edge to reach the piece palette: pick a",
        "  piece, place it with Enter (Enter on the same palette",
        "  cell again un-picks it). Trash removes a piece, Clear",
        "  All empties the board, Reset restores the standard",
        "  starting position, Import FEN pastes a FEN",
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
        "  Show legal moves, show all legal moves, the fifty-move",
        "  rule, and threefold repetition. Hints and Undo/Redo",
        "  (PvP/PvE only) are game rules too — turn one off and",
        "  its button disappears from the in-game menu. Unlike",
        "  Theme, these save/load only when you ask to, in the",
        "  Game Rules screen itself.",
        "",
        "SLASH COMMANDS  (press T, then type one of these; the",
        "  command line stays open until you press Escape, so you",
        "  can run several in a row)",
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
        "  /eval           Ask the Analysis engine to evaluate the",
        "                  analysis position and show its best move.",
        "  /hint           Highlight an engine's suggested move for",
        "                  a few seconds (PvP and PvE, if Hints is on).",
        "  /s              Engine Settings (not during PvE/EvE games).",
        "  /sendraw <text> Send a raw line to the default engine.",
        "  /gm <rule> <v>  Set a game rule from the command line:",
        "                  show_legal_moves, show_all_legal_moves,",
        "                  fifty_move_rule, threefold_repetition,",
        "                  hints_enabled, or undo_redo_enabled,",
        "                  each true/false.",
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
        "own legal move generator (checks, castling — including",
        "a custom king/rook arrangement, en passant, promotion,",
        "the fifty-move rule, checkmate/stalemate), its own",
        "notation and move history, its own rendering.",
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
        "  Play PvP, or against a real imported UCI engine in",
        "  PvE/EvE — drop any engine's executable into the",
        "  engines folder and Engine Settings builds its options",
        "  screen straight from what the engine itself reports.",
        "  /sendraw talks to it directly for anything else.",
        "  Each engine has its own depth, think time and live",
        "  ENGINE INFO panel (its time can come from the engine,",
        "  the UI, or a hybrid of both) — set independently per",
        "  role (PvE opponent, EvE White/Black, Analysis) from the",
        "  engine picker, even when two roles share one engine.",
        "  Hints light up the suggested move, always checked",
        "  against the position's real legal moves first.",
        "  Edit a position from scratch or via FEN, review a",
        "  game move-by-move in Analysis, and customize the",
        "  board's entire look with a live preview.",
        "",
        "WHERE IT'S HEADED",
        "  A richer Analysis mode and a puzzle mode with its own",
        "  difficulty rating.",
        "",
        "LICENSE",
        "  This program is free software: you can redistribute it",
        "  and/or modify it under the terms of the GNU General",
        "  Public License as published by the Free Software",
        "  Foundation, either version 3 of the License, or (at",
        "  your option) any later version.",
        "",
        "  This program is distributed in the hope that it will",
        "  be useful, but WITHOUT ANY WARRANTY; without even the",
        "  implied warranty of MERCHANTABILITY or FITNESS FOR A",
        "  PARTICULAR PURPOSE. See the GNU GPL for more details.",
        "",
        "  Copyright (C) 2026 ax82l",
        "  Licensed under the GNU GPL v3.",
        "",
        "Built one version at a time.",
    };
}

inline std::vector<std::string> licenseFallbackLines() {
    return {
        "Could not find license.txt next to the program.",
        "",
        "This program is free software: you can redistribute it",
        "and/or modify it under the terms of the GNU General",
        "Public License as published by the Free Software",
        "Foundation, either version 3 of the License, or (at",
        "your option) any later version. See:",
        "https://www.gnu.org/licenses/gpl-3.0.txt",
    };
}

std::vector<std::string> loadLicenseLines(const std::string& exeDir);

}
