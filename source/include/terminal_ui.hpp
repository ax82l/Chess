// terminal_ui.hpp
// Chess by ax82l
//
// Renders using the terminal's alternate screen buffer (the same trick
// vim/htop use) so the board stays fixed in place and redraws in place
// instead of scrolling the terminal history on every move.
#pragma once
#include <optional>
#include <vector>
#include "board.hpp"
#include "color_theme.hpp"
#include "app_context.hpp"

namespace chess::ui {

// Enters the alternate screen buffer and hides the cursor. Call once at
// program start.
void initScreen();

// Leaves the alternate screen buffer and restores the cursor. Call once at
// program exit (including on early exits) so the user's shell is left clean.
void shutdownScreen();

// What to highlight on top of the plain theme colors, computed fresh each
// frame from the current AppContext (last move, check, legal-move dots).
struct BoardHighlights {
    std::optional<Square> lastMoveFrom;
    std::optional<Square> lastMoveTo;
    std::optional<Square> checkSquare;
    std::vector<Square> legalDestinations; // only populated when relevant
    std::optional<Square> cursorSquare;    // in-game arrow-key cursor
    std::optional<Square> selectedSquare;  // the picked-up piece, if any
};

// Full-frame redraw. Dispatches internally based on ctx.state: the main
// menu (and its "New Game" mode-select sub-screen) gets its own layout;
// InGame/InEditor/InAnalysis get the board + a right-hand technical panel.
// `board`/`highlights` are ignored when ctx.state == MainMenu.
void renderFrame(const AppContext& ctx, const Board& boardToShow,
                  const BoardHighlights& highlights);

} // namespace chess::ui
