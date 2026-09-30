// settings_overlay.cpp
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
#include "settings_overlay.hpp"
#include "ui_prompts.hpp"
#include "terminal_ui.hpp"
#include <algorithm>
#include <iostream>

namespace chess {

using input::Key;
using input::KeyPress;
using PickTarget = EngineSettingsOverlay::PickTarget;

EngineSlot slotForPickTarget(PickTarget pt) {
    switch (pt) {
        case PickTarget::PveOpponent: return EngineSlot::Pve;
        case PickTarget::EveWhite:    return EngineSlot::EveWhite;
        case PickTarget::EveBlack:    return EngineSlot::EveBlack;
        case PickTarget::Analysis:    return EngineSlot::Analysis;
        case PickTarget::None:        return EngineSlot::Default;
    }
    return EngineSlot::Default;
}

void openEnginePicker(AppContext& ctx, PickTarget target) {
    ctx.engineManager.rescan();
    ctx.settingsOpen = true;
    ctx.engineSettingsUi.pane = EngineSettingsPane::EngineList;
    ctx.engineSettingsUi.engineList.index = 0;
    ctx.engineSettingsUi.pickTarget = target;
}

namespace {

void assignPickedEngine(AppContext& ctx, PickTarget target, const std::string& id) {
    switch (target) {
        case PickTarget::PveOpponent: ctx.pveEngineId = id; break;
        case PickTarget::EveWhite:    ctx.eveWhiteEngineId = id; break;
        case PickTarget::EveBlack:    ctx.eveBlackEngineId = id; break;
        case PickTarget::Analysis:    ctx.analysisEngineId = id; ctx.analysisEngineSession.reset(); break;
        case PickTarget::None: break;
    }
}

void pushLiveOptionUpdate(AppContext& ctx, const std::string& engineId, const std::string& name, const std::string& value) {
    UciEngine* candidates[] = {
        ctx.activeEngineSession.get(), ctx.gameEngineWhite.get(),
        ctx.gameEngineBlack.get(), ctx.analysisEngineSession.get()
    };
    for (UciEngine* e : candidates) {
        if (e && e->info().id == engineId && e->alive()) e->setOption(name, value);
    }
}

void handleEngineOptionValueEdit(AppContext& ctx, EngineInfo& engine, const UciOptionSpec& spec) {
    ctx.menu.themeEditingField = true;
    ui::BoardHighlights noHighlights; Board dummy;
    ui::renderFrame(ctx, dummy, noHighlights);
    std::cout << " " << spec.name;
    if (spec.type == UciOptionType::Spin) std::cout << " (" << spec.min << ".." << spec.max << ")";
    if (spec.type == UciOptionType::Combo && !spec.comboVars.empty()) {
        std::cout << " (one of:";
        for (const auto& v : spec.comboVars) std::cout << " " << v;
        std::cout << ")";
    }
    std::cout << ": " << std::flush;

    input::LineInput line = input::readLine();
    ctx.menu.themeEditingField = false;
    if (line.cancelled || line.text.empty()) return;

    if (spec.type == UciOptionType::Spin) {
        try {
            long v = std::stol(line.text);
            if (spec.max > spec.min) v = std::clamp(v, spec.min, spec.max);
            ctx.engineManager.setOptionValue(engine.id, spec.name, std::to_string(v));
        } catch (...) { ctx.statusMessage = "Not a number."; return; }
    } else if (spec.type == UciOptionType::Combo) {
        if (!spec.comboVars.empty() &&
            std::find(spec.comboVars.begin(), spec.comboVars.end(), line.text) == spec.comboVars.end()) {
            ctx.statusMessage = "Not one of this option's allowed values.";
            return;
        }
        ctx.engineManager.setOptionValue(engine.id, spec.name, line.text);
    } else {
        ctx.engineManager.setOptionValue(engine.id, spec.name, line.text);
    }

    auto values = ctx.engineManager.optionValuesFor(engine.id);
    pushLiveOptionUpdate(ctx, engine.id, spec.name, values[spec.name]);
    ctx.statusMessage = spec.name + " updated.";
}

}

void handleSettingsKey(AppContext& ctx, const KeyPress& kp) {
    auto& ui_ = ctx.engineSettingsUi;
    EngineSlot slot = slotForPickTarget(ui_.pickTarget);
    bool isPicker = (ui_.pickTarget != PickTarget::None);

    if (ui_.pane == EngineSettingsPane::EngineList) {
        int rowCount = static_cast<int>(ctx.engineManager.engines().size()) + 2;
        if (kp.key == Key::Escape) { ctx.settingsOpen = false; ui_.pickTarget = PickTarget::None; return; }
        if (kp.key == Key::Up)   { ui_.engineList.move(-1, rowCount); return; }
        if (kp.key == Key::Down) { ui_.engineList.move(1, rowCount); return; }
        if (kp.key == Key::Right) {
            const auto& list = ctx.engineManager.engines();
            int at = ui_.engineList.index;
            if (at < static_cast<int>(list.size())) {
                std::string id = list[at].id;
                std::string error;
                if (!ctx.engineManager.queryOptions(id, error)) { ctx.statusMessage = error; return; }
                ui_.openEngineId = id;
                ui_.pane = EngineSettingsPane::OptionList;
                ui_.optionList.index = 0;
            }
            return;
        }
        if (kp.key != Key::Enter) return;

        const auto& engines = ctx.engineManager.engines();
        int idx = ui_.engineList.index;
        if (idx < static_cast<int>(engines.size())) {
            std::string id = engines[idx].id;
            if (isPicker) {
                assignPickedEngine(ctx, ui_.pickTarget, id);
                ctx.statusMessage = (engines[idx].queried ? engines[idx].displayName : engines[idx].id) + " selected.";
                ui_.pickTarget = PickTarget::None;
                ctx.settingsOpen = false;
                return;
            }
            std::string error;
            if (!ctx.engineManager.queryOptions(id, error)) { ctx.statusMessage = error; return; }
            ui_.openEngineId = id;
            ui_.pane = EngineSettingsPane::OptionList;
            ui_.optionList.index = 0;
        } else if (idx == static_cast<int>(engines.size())) {
            ctx.engineManager.rescan();
            ui_.engineList.index = 0;
            ctx.statusMessage = "Rescanned engines folder.";
        } else {
            ui_.pickTarget = PickTarget::None;
            ctx.settingsOpen = false;
        }
        return;
    }

    EngineInfo* engine = ctx.engineManager.find(ui_.openEngineId);
    if (!engine) { ui_.pane = EngineSettingsPane::EngineList; return; }
    EngineGameSettings slotSettings = loadSlotSettings(slot);
    const int kSpecialRows = slotSettings.showInfo ? 4 : 3;
    int rowCount = kSpecialRows + static_cast<int>(engine->options.size()) + 2;

    if (kp.key == Key::Escape) { ui_.pane = EngineSettingsPane::EngineList; return; }
    if (kp.key == Key::Up)   { ui_.optionList.move(-1, rowCount); return; }
    if (kp.key == Key::Down) { ui_.optionList.move(1, rowCount); return; }

    if (ui_.optionList.index < kSpecialRows) {
        EngineGameSettings gs = slotSettings;
        int row = ui_.optionList.index;
        bool left = (kp.key == Key::Left), right = (kp.key == Key::Right), enter = (kp.key == Key::Enter);
        if (!left && !right && !enter) return;
        if (row == 0) {
            if (enter) { int v = gs.depth; if (!ui_prompts::promptNonNegativeInt(ctx, "Depth (0 = unlimited)", v)) return; gs.depth = v; }
            else gs.depth = std::max(0, gs.depth + (right ? 1 : -1));
        } else if (row == 1) {
            if (enter) { int v = gs.thinkTimeMs; if (!ui_prompts::promptNonNegativeInt(ctx, "Think time in ms (0 = unlimited)", v)) return; gs.thinkTimeMs = v; }
            else gs.thinkTimeMs = std::max(0, gs.thinkTimeMs + (right ? 100 : -100));
        } else if (row == 2) {
            gs.showInfo = !gs.showInfo;
        } else {
            gs.timeSource = cycleEngineTimeSource(gs.timeSource, left ? -1 : 1);
        }
        saveSlotSettings(slot, gs);
        return;
    }

    int idx = ui_.optionList.index - kSpecialRows;
    if (idx < static_cast<int>(engine->options.size())) {
        const UciOptionSpec& spec = engine->options[idx];
        auto values = ctx.engineManager.optionValuesFor(engine->id);
        std::string current = values.count(spec.name) ? values[spec.name] : spec.defaultValue;

        if (kp.key == Key::Left || kp.key == Key::Right) {
            int dir = (kp.key == Key::Right) ? 1 : -1;
            if (spec.type == UciOptionType::Spin) {
                long v = 0;
                try { v = std::stol(current); } catch (...) { v = 0; }
                v += dir;
                if (spec.max > spec.min) v = std::clamp(v, spec.min, spec.max);
                ctx.engineManager.setOptionValue(engine->id, spec.name, std::to_string(v));
            } else if (spec.type == UciOptionType::Combo && !spec.comboVars.empty()) {
                auto it = std::find(spec.comboVars.begin(), spec.comboVars.end(), current);
                size_t pos = (it == spec.comboVars.end()) ? 0 : static_cast<size_t>(it - spec.comboVars.begin());
                size_t n = spec.comboVars.size();
                pos = (pos + n + static_cast<size_t>(dir)) % n;
                ctx.engineManager.setOptionValue(engine->id, spec.name, spec.comboVars[pos]);
            } else {
                return;
            }
            auto updated = ctx.engineManager.optionValuesFor(engine->id);
            pushLiveOptionUpdate(ctx, engine->id, spec.name, updated[spec.name]);
            return;
        }

        if (kp.key != Key::Enter) return;
        switch (spec.type) {
            case UciOptionType::Check: {
                std::string next = (current == "true") ? "false" : "true";
                ctx.engineManager.setOptionValue(engine->id, spec.name, next);
                pushLiveOptionUpdate(ctx, engine->id, spec.name, next);
                break;
            }
            case UciOptionType::Button: {
                bool sent = false;
                UciEngine* candidates[] = {
                    ctx.activeEngineSession.get(), ctx.gameEngineWhite.get(),
                    ctx.gameEngineBlack.get(), ctx.analysisEngineSession.get()
                };
                for (UciEngine* e : candidates) {
                    if (e && e->info().id == engine->id && e->alive()) { e->setOption(spec.name, ""); sent = true; }
                }
                ctx.statusMessage = sent ? spec.name + " sent."
                    : "Buttons only take effect while this engine has an active session.";
                break;
            }
            case UciOptionType::Spin:
            case UciOptionType::Combo:
            case UciOptionType::String:
                handleEngineOptionValueEdit(ctx, *engine, spec);
                break;
        }
        return;
    }

    if (kp.key != Key::Enter) return;
    if (idx == static_cast<int>(engine->options.size())) {
        if (isPicker) {
            assignPickedEngine(ctx, ui_.pickTarget, engine->id);
            ctx.statusMessage = engine->displayName + " selected for " + engineSlotLabel(slot) + ".";
            ui_.pickTarget = PickTarget::None;
            ctx.settingsOpen = false;
        } else {
            ctx.engineManager.setDefaultEngineId(engine->id);
            ctx.statusMessage = engine->displayName + " set as the default engine.";
        }
    } else {
        ui_.pane = EngineSettingsPane::EngineList;
    }
}

}
