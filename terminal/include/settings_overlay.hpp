// settings_overlay.hpp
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
#include "terminal_input.hpp"
#include "engine_slots.hpp"

namespace chess {

EngineSlot slotForPickTarget(EngineSettingsOverlay::PickTarget pt);

void openEnginePicker(AppContext& ctx, EngineSettingsOverlay::PickTarget target);

void handleSettingsKey(AppContext& ctx, const input::KeyPress& kp);

}
