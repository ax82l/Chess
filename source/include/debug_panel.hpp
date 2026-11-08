// debug_panel.hpp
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
#include <cstdint>
#include <string>
#include <vector>
#include "app_context.hpp"
#include "board.hpp"

namespace chess::debug {

struct PanelContent {
    std::vector<std::string> side;
    std::vector<std::string> wide;
};

constexpr size_t kSideWidth = 34;

std::string fnv1aHex(const std::string& text);
std::string compactCount(long long value);
std::string clipToColumns(const std::string& text, size_t columns);

PanelContent buildPanel(const AppContext& ctx, const Board& board, int terminalCols, int terminalRows);

std::string footerLine(const AppContext& ctx, int terminalCols);

}
