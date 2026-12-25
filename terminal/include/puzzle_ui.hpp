// puzzle_ui.hpp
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
#include "app_context.hpp"
#include "terminal_input.hpp"

namespace chess {

void openPuzzles(AppContext& ctx);
void leavePuzzleScreen(AppContext& ctx);
void updatePuzzles(AppContext& ctx);
bool puzzleContextActive(const AppContext& ctx);

void handlePuzzleSetupKey(AppContext& ctx, const input::KeyPress& kp);
void handlePuzzleStatsKey(AppContext& ctx, const input::KeyPress& kp);
void handlePuzzleKey(AppContext& ctx, const input::KeyPress& kp);
void handlePuzzlePromotionKey(AppContext& ctx, const input::KeyPress& kp);
void confirmResetPuzzles(AppContext& ctx);
std::string submitPuzzleTyped(AppContext& ctx, const std::string& text);

std::vector<std::string> puzzleSetupLabels(const AppContext& ctx);
std::vector<std::string> puzzleSetupHeader(const AppContext& ctx);
std::vector<std::string> puzzleActionLabels(const AppContext& ctx);
std::vector<std::string> puzzleInfoLines(const AppContext& ctx);
std::vector<std::string> puzzleStatsPage(const AppContext& ctx);
std::vector<std::string> puzzleGeneratorLines(const AppContext& ctx);

}
