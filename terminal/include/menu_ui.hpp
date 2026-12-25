// menu_ui.hpp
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
#include "app_context.hpp"
#include "command.hpp"
#include "terminal_input.hpp"

namespace chess {

void handleMenuRootKey(AppContext& ctx, CommandRouter& router, const input::KeyPress& kp);
void handleModeSelectKey(AppContext& ctx, CommandRouter& router, const input::KeyPress& kp);
void handleThemeKey(AppContext& ctx, const input::KeyPress& kp);
void handleThemeFieldEdit(AppContext& ctx);
void handleGameRulesKey(AppContext& ctx, const input::KeyPress& kp);
void handleTimeControlKey(AppContext& ctx, const input::KeyPress& kp);
void handleTextPageKey(AppContext& ctx, const input::KeyPress& kp, size_t lineCount);
void handleAboutKey(AppContext& ctx, const input::KeyPress& kp);
void handleLicenseKey(AppContext& ctx, const input::KeyPress& kp, size_t lineCount);
void handleConfirmKey(AppContext& ctx, const input::KeyPress& kp);

}
