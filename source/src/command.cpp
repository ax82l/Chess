// command.cpp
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
#include "command.hpp"
#include "color_theme.hpp"
#include <algorithm>
#include <sstream>

namespace chess {

namespace {
    std::string toLower(std::string s) {
        std::transform(s.begin(), s.end(), s.begin(), ::tolower);
        return s;
    }

    std::vector<std::string> tokenize(const std::string& s) {
        std::istringstream iss(s);
        std::vector<std::string> tokens;
        std::string tok;
        while (iss >> tok) tokens.push_back(tok);
        return tokens;
    }

    bool parseBool(const std::string& s, bool& out) {
        std::string v = toLower(s);
        if (v == "true" || v == "on" || v == "1" || v == "yes") { out = true; return true; }
        if (v == "false" || v == "off" || v == "0" || v == "no") { out = false; return true; }
        return false;
    }
}

CommandRouter::CommandRouter() {
    // --- /n (new game) ---
    registerCommand({
        "new", {"n"},
        "/n",
        "Start a new game.",
        false, {AppState::MainMenu, AppState::InGame},
        [](AppContext& ctx, const std::vector<std::string>&) -> CommandOutcome {
            ctx.board.setStartPosition();
            ctx.history.clear();
            ctx.result = GameResult::ONGOING;
            ctx.resultReason.clear();
            ctx.state = AppState::InGame;
            return {true, "New game started. White to move."};
        }
    });

    // --- /r (resign) ---
    registerCommand({
        "resign", {"r"},
        "/r",
        "Resign the current game.",
        false, {AppState::InGame},
        [](AppContext& ctx, const std::vector<std::string>&) -> CommandOutcome {
            if (ctx.result != GameResult::ONGOING) {
                return {false, "The game has already ended."};
            }
            Color resigning = ctx.board.sideToMove();
            ctx.result = (resigning == Color::WHITE) ? GameResult::BLACK_WINS : GameResult::WHITE_WINS;
            ctx.resultReason = "resignation";
            std::string winner = (resigning == Color::WHITE) ? "Black" : "White";
            return {true, winner + " wins by resignation. Type /n for a new game."};
        }
    });

    // --- /d (draw) ---
    registerCommand({
        "draw", {"d"},
        "/d",
        "Offer a draw. (Not implemented yet — will require the other side's agreement.)",
        false, {AppState::InGame},
        [](AppContext&, const std::vector<std::string>&) -> CommandOutcome {
            return {false, "Draw offers aren't implemented yet. Coming in a future version."};
        }
    });

    // --- /fen ---
    registerCommand({
        "fen", {},
        "/fen [fen-string]",
        "In-game: show the current position's FEN. Elsewhere: load a FEN into the editor.",
        false, {AppState::MainMenu, AppState::InGame, AppState::InEditor},
        [](AppContext& ctx, const std::vector<std::string>& args) -> CommandOutcome {
            if (ctx.state == AppState::InGame && args.empty()) {
                return {true, "FEN: " + ctx.board.toFEN()};
            }
            if (args.empty()) {
                return {false, "Usage: /fen <fen-string> (to load a position into the editor)."};
            }
            std::ostringstream joined;
            for (size_t i = 0; i < args.size(); i++) {
                if (i) joined << " ";
                joined << args[i];
            }
            if (!ctx.editorBoard.loadFEN(joined.str())) {
                return {false, "That FEN string couldn't be parsed."};
            }
            ctx.state = AppState::InEditor;
            return {true, "Position loaded into the editor."};
        }
    });

    // --- /san (move history) ---
    registerCommand({
        "san", {},
        "/san",
        "Show the move list for the current game in SAN.",
        false, {AppState::InGame},
        [](AppContext& ctx, const std::vector<std::string>&) -> CommandOutcome {
            if (ctx.history.empty()) return {true, "No moves played yet."};
            std::ostringstream out;
            for (size_t i = 0; i < ctx.history.size(); i++) {
                if (i % 2 == 0) out << (i / 2 + 1) << ". ";
                out << ctx.history[i].san << " ";
            }
            return {true, out.str()};
        }
    });

    // --- /gm (game rule) ---
    registerCommand({
        "gm", {},
        "/gm <rule> <value>",
        "Set a game rule. Currently supported: showlegalmoves <true|false>.",
        false, {AppState::MainMenu, AppState::InGame},
        [](AppContext& ctx, const std::vector<std::string>& args) -> CommandOutcome {
            if (args.size() != 2) {
                return {false, "Usage: /gm <rule> <value>. Example: /gm showlegalmoves true"};
            }
            std::string rule = toLower(args[0]);
            if (rule == "showlegalmoves") {
                bool value;
                if (!parseBool(args[1], value)) {
                    return {false, "Expected true/false for showlegalmoves."};
                }
                ctx.rules.showLegalMoves = value;
                return {true, std::string("showlegalmoves set to ") + (value ? "true" : "false") + "."};
            }
            return {false, "Unknown rule: '" + args[0] + "'."};
        }
    });

    // --- /s (settings overlay) ---
    registerCommand({
        "settings", {"s"},
        "/s",
        "Open settings (works from anywhere; /exit closes it and returns you here).",
        true, {},
        [](AppContext& ctx, const std::vector<std::string>&) -> CommandOutcome {
            ctx.settingsOpen = true;
            return {true, "Settings opened. Try /theme <light-hex> <dark-hex>, or /exit to close."};
        }
    });

    // --- /theme ---
    registerCommand({
        "theme", {},
        "/theme <light-hex> <dark-hex>",
        "Set board colors, e.g. /theme EBECD0 779556",
        true, {},
        [](AppContext& ctx, const std::vector<std::string>& args) -> CommandOutcome {
            if (args.size() != 2) {
                return {false, "Usage: /theme <light-hex> <dark-hex>, e.g. /theme EBECD0 779556"};
            }
            if (!ui::isValidHex(args[0]) || !ui::isValidHex(args[1])) {
                return {false, "Both colors must be valid hex codes (e.g. #EBECD0 or EBECD0)."};
            }
            ctx.settings.theme.lightSquare = ui::hexToRgb(args[0]);
            ctx.settings.theme.darkSquare = ui::hexToRgb(args[1]);
            return {true, "Theme updated."};
        }
    });

    // --- /exit ---
    registerCommand({
        "exit", {"quit"},
        "/exit",
        "Close settings if open; otherwise leave the current mode (or quit from the main menu).",
        true, {},
        [](AppContext& ctx, const std::vector<std::string>&) -> CommandOutcome {
            if (ctx.settingsOpen) {
                ctx.settingsOpen = false;
                return {true, "Settings closed."};
            }
            if (ctx.state == AppState::MainMenu) {
                ctx.quitRequested = true;
                return {true, "Goodbye."};
            }
            // Leaving InGame this way abandons the game without recording a
            // result. A confirmation prompt is a reasonable future addition.
            ctx.state = AppState::MainMenu;
            return {true, "Returned to the main menu."};
        }
    });

    // --- /help ---
    registerCommand({
        "help", {"h", "?"},
        "/help",
        "List commands available right now.",
        true, {},
        [this](AppContext& ctx, const std::vector<std::string>&) -> CommandOutcome {
            std::ostringstream out;
            out << "Commands available in " << appStateName(ctx.state) << ":\n";
            for (const CommandSpec* spec : commandsFor(ctx.state)) {
                out << "  " << spec->syntax << " - " << spec->description << "\n";
            }
            return {true, out.str()};
        }
    });
}

void CommandRouter::registerCommand(CommandSpec spec) {
    commands_.push_back(std::move(spec));
}

const CommandSpec* CommandRouter::findByToken(const std::string& token) const {
    std::string lower = toLower(token);
    for (const CommandSpec& spec : commands_) {
        if (spec.name == lower) return &spec;
        for (const std::string& alias : spec.aliases) {
            if (alias == lower) return &spec;
        }
    }
    return nullptr;
}

bool CommandRouter::tryHandle(const std::string& input, AppContext& ctx, CommandOutcome& outcome) const {
    if (input.empty() || input[0] != '/') return false;

    std::vector<std::string> tokens = tokenize(input.substr(1));
    if (tokens.empty()) {
        outcome = {false, "Empty command."};
        return true;
    }

    const CommandSpec* spec = findByToken(tokens[0]);
    if (!spec) {
        outcome = {false, "Unknown command: /" + tokens[0] + ". Type /help for a list."};
        return true;
    }

    if (!spec->allowedIn(ctx.state)) {
        outcome = {false, "/" + spec->name + " isn't available in " + appStateName(ctx.state) + "."};
        return true;
    }

    std::vector<std::string> args(tokens.begin() + 1, tokens.end());
    outcome = spec->handler(ctx, args);
    return true;
}

std::vector<const CommandSpec*> CommandRouter::commandsFor(AppState state) const {
    std::vector<const CommandSpec*> result;
    for (const CommandSpec& spec : commands_) {
        if (spec.allowedIn(state)) result.push_back(&spec);
    }
    return result;
}

} // namespace chess
