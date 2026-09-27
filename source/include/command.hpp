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
#pragma once
#include <functional>
#include <string>
#include <vector>
#include "app_context.hpp"

namespace chess {

struct CommandOutcome {
    bool success = true;
    std::string message;
};

using CommandHandler = std::function<CommandOutcome(AppContext&, const std::vector<std::string>& args)>;

struct CommandSpec {
    std::string name;
    std::vector<std::string> aliases;
    std::string syntax;
    std::string description;
    bool isGlobal = false;
    std::vector<AppState> allowedStates;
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

    bool tryHandle(const std::string& input, AppContext& ctx, CommandOutcome& outcome) const;

    std::vector<const CommandSpec*> commandsFor(AppState state) const;

private:
    std::vector<CommandSpec> commands_;

    void registerCommand(CommandSpec spec);
    const CommandSpec* findByToken(const std::string& token) const;
};

}
