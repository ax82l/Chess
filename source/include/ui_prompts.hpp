// ui_prompts.hpp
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
#include "app_context.hpp"

namespace chess::ui_prompts {

// Renders the current frame, prints `prompt` and reads one line of text.
std::string promptLine(AppContext& ctx, const std::string& prompt, bool& cancelled);

// Same, but parses a non-negative integer. Returns false (leaving `out`
// untouched) if cancelled, empty, not a number, or negative.
bool promptNonNegativeInt(AppContext& ctx, const std::string& prompt, int& out);

}
