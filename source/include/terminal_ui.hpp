// terminal_ui.hpp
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
