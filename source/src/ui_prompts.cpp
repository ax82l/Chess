// ui_prompts.cpp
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
#include "ui_prompts.hpp"
#include <iostream>
#include "terminal_ui.hpp"
#include "terminal_input.hpp"

namespace chess::ui_prompts {

std::string promptLine(AppContext& ctx, const std::string& prompt, bool& cancelled) {
    ctx.menu.themeEditingField = true;
    ui::BoardHighlights noHighlights;
    Board dummy;
    ui::renderFrame(ctx, dummy, noHighlights);
    std::cout << " " << prompt << ": " << std::flush;
    input::LineInput line = input::readLine();
    ctx.menu.themeEditingField = false;
    cancelled = line.cancelled || line.text.empty();
    return line.text;
}

bool promptBoundedLong(AppContext& ctx, const std::string& prompt, long long lo, long long hi, long long& out) {
    bool cancelled = false;
    std::string text = promptLine(ctx, prompt, cancelled);
    if (cancelled) return false;
    std::string digits;
    for (char c : text) if (c != ',' && c != ' ') digits += c;
    try {
        size_t used = 0;
        long long v = std::stoll(digits, &used);
        if (used != digits.size()) { ctx.statusMessage = "Not a number."; return false; }
        if (v < lo || v > hi) {
            ctx.statusMessage = "Must be between " + std::to_string(lo) + " and " + std::to_string(hi) + ".";
            return false;
        }
        out = v;
        return true;
    } catch (...) {
        ctx.statusMessage = "Not a number.";
        return false;
    }
}

bool promptNonNegativeInt(AppContext& ctx, const std::string& prompt, int& out) {
    bool cancelled = false;
    std::string text = promptLine(ctx, prompt, cancelled);
    if (cancelled) return false;
    try {
        int v = std::stoi(text);
        if (v < 0) { ctx.statusMessage = "Must be 0 or more."; return false; }
        out = v;
        return true;
    } catch (...) {
        ctx.statusMessage = "Not a number.";
        return false;
    }
}

}
