// command.hpp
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
// Every slash command (/n, /r, /fen, /theme, ...) is one entry in this
// table: a name, aliases, which states it's allowed in (or "global" if
// it works everywhere), a syntax hint for /help, and a handler function.
// Adding a new command means adding one CommandSpec — nothing else in the
// app needs to know it exists.
#pragma once
#include <functional>
#include <string>
#include <vector>
#include "app_context.hpp"

namespace chess {

struct CommandOutcome {
    bool success = true;
    std::string message; // shown in the status area regardless of success
};

using CommandHandler = std::function<CommandOutcome(AppContext&, const std::vector<std::string>& args)>;

struct CommandSpec {
    std::string name;                  // canonical, e.g. "theme"
    std::vector<std::string> aliases;  // e.g. {"s"} for engine settings
    std::string syntax;                // shown by /help, e.g. "/theme p <light-hex> <dark-hex>"
    std::string description;           // one line, shown by /help
    bool isGlobal = false;             // true = works in any state (e.g. /s, /exit, /theme, /help)
    std::vector<AppState> allowedStates; // ignored if isGlobal is true
    CommandHandler handler;

    bool allowedIn(AppState s) const {
        if (isGlobal) return true;
        for (AppState allowed : allowedStates) if (allowed == s) return true;
        return false;
    }
};

class CommandRouter {
public:
    CommandRouter();

    // Returns true if `input` looked like a command (started with '/') and
    // was handled (successfully or not — check the outcome for that).
    // Returns false if `input` isn't a command at all (e.g. a SAN move),
    // in which case the caller should treat it as game input instead.
    bool tryHandle(const std::string& input, AppContext& ctx, CommandOutcome& outcome) const;

    // All commands usable in the given state, for /help to list.
    std::vector<const CommandSpec*> commandsFor(AppState state) const;

private:
    std::vector<CommandSpec> commands_;

    void registerCommand(CommandSpec spec);
    const CommandSpec* findByToken(const std::string& token) const;
};

} // namespace chess
