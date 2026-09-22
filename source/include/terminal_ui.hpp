// terminal_ui.hpp
// Chess by ax82l
#pragma once
#include <optional>
#include <vector>
#include "board.hpp"
#include "color_theme.hpp"
#include "app_context.hpp"

namespace chess::ui {

void initScreen();
void shutdownScreen();

struct BoardHighlights {
    std::optional<Square> lastMoveFrom;
    std::optional<Square> lastMoveTo;
    std::optional<Square> checkSquare;
    std::vector<Square> legalDestinations;
    std::optional<Square> cursorSquare;
    std::optional<Square> selectedSquare;
};

// Full-frame redraw. Dispatches internally based on ctx.confirm, ctx.chat,
// and ctx.state/ctx.menu.subScreen. `board`/`highlights` are only used for
// the board screens (InGame/InEditor/InAnalysis).
void renderFrame(const AppContext& ctx, const Board& boardToShow, const BoardHighlights& highlights);

} // namespace chess::ui
