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
