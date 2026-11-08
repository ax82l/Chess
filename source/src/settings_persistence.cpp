// settings_persistence.cpp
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
#include "settings_persistence.hpp"
#include "color_theme.hpp"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <fcntl.h>
#include <unistd.h>
#include <algorithm>
#include <sstream>
#include <map>
#include <set>

namespace chess {

std::string settingsFilePath() {
    const char* home = std::getenv("HOME");
    if (!home || std::string(home).empty()) return "";
    return std::string(home) + "/.chess_by_ax82l_settings.txt";
}

namespace {
    using KV = std::map<std::string, std::string>;

    std::string shapeToString(ui::PieceShape s) {
        switch (s) {
            case ui::PieceShape::Normal: return "normal";
            case ui::PieceShape::Letter: return "letter";
            case ui::PieceShape::Blindfold: return "blindfold";
        }
        return "normal";
    }
    ui::PieceShape shapeFromString(const std::string& s) {
        if (s == "letter") return ui::PieceShape::Letter;
        if (s == "blindfold") return ui::PieceShape::Blindfold;
        return ui::PieceShape::Normal;
    }
    std::string boolToString(bool v) { return v ? "true" : "false"; }
    std::string timeSourceToString(EngineTimeSource s) {
        switch (s) {
            case EngineTimeSource::Engine: return "engine";
            case EngineTimeSource::Ui:     return "ui";
            case EngineTimeSource::Hybrid: return "hybrid";
        }
        return "engine";
    }
    EngineTimeSource timeSourceFromString(const std::string& s) {
        if (s == "ui") return EngineTimeSource::Ui;
        if (s == "hybrid") return EngineTimeSource::Hybrid;
        return EngineTimeSource::Engine;
    }
    bool boolFromString(const std::string& s, bool fallback) {
        if (s == "true" || s == "1") return true;
        if (s == "false" || s == "0") return false;
        return fallback;
    }

    KV readAll() {
        KV values;
        std::string path = settingsFilePath();
        if (path.empty()) return values;
        std::ifstream in(path);
        if (!in.is_open()) return values;
        std::string line;
        while (std::getline(in, line)) {
            auto eq = line.find('=');
            if (eq == std::string::npos) continue;
            values[line.substr(0, eq)] = line.substr(eq + 1);
        }
        return values;
    }

    std::string sanitizeValue(const std::string& v) {
        std::string out;
        out.reserve(v.size());
        for (char c : v) {
            if (c == '\n' || c == '\r') out += ' ';
            else out += c;
        }
        return out;
    }

    bool writeAll(const KV& values) {
        std::string path = settingsFilePath();
        if (path.empty()) return false;
        std::string tmpPath = path + ".tmp." + std::to_string(static_cast<long>(getpid()));
        {
            std::ofstream out(tmpPath, std::ios::trunc);
            if (!out.is_open()) return false;
            for (const auto& [k, v] : values) out << sanitizeValue(k) << "=" << sanitizeValue(v) << "\n";
            out.flush();
            if (!out.good()) {
                out.close();
                std::remove(tmpPath.c_str());
                return false;
            }
        }
        int fd = open(tmpPath.c_str(), O_RDONLY);
        if (fd >= 0) {
            fsync(fd);
            close(fd);
        }
        if (std::rename(tmpPath.c_str(), path.c_str()) != 0) {
            std::remove(tmpPath.c_str());
            return false;
        }
        return true;
    }
}

bool saveSettings(const Settings& settings) {
    KV values = readAll();
    const ui::Theme& t = settings.theme;
    values["light_square"] = ui::rgbToHex(t.lightSquare);
    values["dark_square"] = ui::rgbToHex(t.darkSquare);
    values["white_piece"] = ui::rgbToHex(t.whitePiecePreference);
    values["black_piece"] = ui::rgbToHex(t.blackPiecePreference);
    values["piece_shape"] = shapeToString(t.pieceShape);
    values["show_coordinates"] = boolToString(t.showCoordinates);
    values["use_unicode_pieces"] = boolToString(settings.useUnicodePieces);
    return writeAll(values);
}

bool loadSettings(Settings& settings) {
    KV values = readAll();
    if (values.empty()) return false;

    ui::Theme& t = settings.theme;
    if (auto it = values.find("light_square"); it != values.end() && ui::isValidHex(it->second)) t.lightSquare = ui::hexToRgb(it->second);
    if (auto it = values.find("dark_square"); it != values.end() && ui::isValidHex(it->second)) t.darkSquare = ui::hexToRgb(it->second);
    if (auto it = values.find("white_piece"); it != values.end() && ui::isValidHex(it->second)) t.whitePiecePreference = ui::hexToRgb(it->second);
    if (auto it = values.find("black_piece"); it != values.end() && ui::isValidHex(it->second)) t.blackPiecePreference = ui::hexToRgb(it->second);
    if (auto it = values.find("piece_shape"); it != values.end()) t.pieceShape = shapeFromString(it->second);
    if (auto it = values.find("show_coordinates"); it != values.end()) t.showCoordinates = boolFromString(it->second, t.showCoordinates);
    if (auto it = values.find("use_unicode_pieces"); it != values.end()) settings.useUnicodePieces = boolFromString(it->second, settings.useUnicodePieces);
    return true;
}

bool saveGameRules(const GameRules& rules) {
    KV values = readAll();
    values["gm_show_legal_moves"] = boolToString(rules.showLegalMoves);
    values["gm_show_all_legal_moves"] = boolToString(rules.showAllLegalMoves);
    values["gm_fifty_move_rule"] = boolToString(rules.fiftyMoveRule);
    values["gm_threefold_repetition"] = boolToString(rules.threefoldRepetition);
    values["gm_hints_enabled"] = boolToString(rules.hintsEnabled);
    values["gm_undo_redo_enabled"] = boolToString(rules.undoRedoEnabled);
    return writeAll(values);
}

bool loadGameRules(GameRules& rules) {
    KV values = readAll();
    bool found = false;
    if (auto it = values.find("gm_show_legal_moves"); it != values.end()) { rules.showLegalMoves = boolFromString(it->second, rules.showLegalMoves); found = true; }
    if (auto it = values.find("gm_show_all_legal_moves"); it != values.end()) { rules.showAllLegalMoves = boolFromString(it->second, rules.showAllLegalMoves); found = true; }
    if (auto it = values.find("gm_fifty_move_rule"); it != values.end()) { rules.fiftyMoveRule = boolFromString(it->second, rules.fiftyMoveRule); found = true; }
    if (auto it = values.find("gm_threefold_repetition"); it != values.end()) { rules.threefoldRepetition = boolFromString(it->second, rules.threefoldRepetition); found = true; }
    if (auto it = values.find("gm_hints_enabled"); it != values.end()) { rules.hintsEnabled = boolFromString(it->second, rules.hintsEnabled); found = true; }
    if (auto it = values.find("gm_undo_redo_enabled"); it != values.end()) { rules.undoRedoEnabled = boolFromString(it->second, rules.undoRedoEnabled); found = true; }
    return found;
}

namespace {
    const std::string kEngineOptPrefix = "engine_opt.";
}

bool saveDebugSettings(const DebugSettings& debug) {
    KV values = readAll();
    values["debug_panel"] = boolToString(debug.panel);
    values["log_level"] = log::levelName(debug.level);
    return writeAll(values);
}

bool loadDebugSettings(DebugSettings& debug) {
    KV values = readAll();
    if (auto it = values.find("debug_panel"); it != values.end()) debug.panel = boolFromString(it->second, debug.panel);
    if (auto it = values.find("log_level"); it != values.end()) {
        if (auto level = log::parseLevel(it->second)) debug.level = *level;
    }
    return !values.empty();
}

std::map<std::string, std::string> loadEngineOptionValues(const std::string& engineId) {
    std::map<std::string, std::string> result;
    KV values = readAll();
    std::string prefix = kEngineOptPrefix + engineId + ".";
    for (const auto& [k, v] : values) {
        if (k.rfind(prefix, 0) == 0) result[k.substr(prefix.size())] = v;
    }
    return result;
}

bool saveEngineOptionValue(const std::string& engineId, const std::string& optionName, const std::string& value) {
    KV values = readAll();
    values[kEngineOptPrefix + engineId + "." + optionName] = value;
    return writeAll(values);
}

bool pruneEngineOptions(const std::vector<std::string>& presentEngineIds) {
    KV values = readAll();
    std::set<std::string> present(presentEngineIds.begin(), presentEngineIds.end());
    bool changed = false;
    for (auto it = values.begin(); it != values.end(); ) {
        const std::string cfgPrefix = "engine_cfg.";
        if (it->first.rfind(cfgPrefix, 0) == 0) {
            std::string rest = it->first.substr(cfgPrefix.size());
            auto dot = rest.find('.');
            std::string engineId = (dot == std::string::npos) ? rest : rest.substr(0, dot);
            if (!present.count(engineId)) { it = values.erase(it); changed = true; continue; }
        }
        if (it->first.rfind(kEngineOptPrefix, 0) == 0) {
            std::string rest = it->first.substr(kEngineOptPrefix.size());
            auto dot = rest.find('.');
            std::string engineId = (dot == std::string::npos) ? rest : rest.substr(0, dot);
            if (!present.count(engineId)) { it = values.erase(it); changed = true; continue; }
        }
        ++it;
    }
    if (!changed) return true;
    return writeAll(values);
}

EngineGameSettings loadEngineSlotSettings(const std::string& slotKey) {
    EngineGameSettings result;
    KV values = readAll();
    std::string prefix = "slot_cfg." + slotKey + ".";
    try {
        auto d = values.find(prefix + "depth");
        auto t = values.find(prefix + "time");
        auto i = values.find(prefix + "info");
        auto ts = values.find(prefix + "time_src");
        if (ts != values.end()) result.timeSource = timeSourceFromString(ts->second);
        if (d != values.end()) result.depth = std::max(0, std::stoi(d->second));
        if (t != values.end()) result.thinkTimeMs = std::max(0, std::stoi(t->second));
        if (i != values.end()) result.showInfo = (i->second == "1");
    } catch (...) {}
    return result;
}

bool saveEngineSlotSettings(const std::string& slotKey, const EngineGameSettings& settings) {
    KV values = readAll();
    std::string prefix = "slot_cfg." + slotKey + ".";
    values[prefix + "depth"] = std::to_string(settings.depth);
    values[prefix + "time"] = std::to_string(settings.thinkTimeMs);
    values[prefix + "info"] = settings.showInfo ? "1" : "0";
    values[prefix + "time_src"] = timeSourceToString(settings.timeSource);
    return writeAll(values);
}

std::string loadDefaultEngineId() {
    KV values = readAll();
    auto it = values.find("default_engine_id");
    return it != values.end() ? it->second : std::string();
}

bool saveDefaultEngineId(const std::string& engineId) {
    KV values = readAll();
    values["default_engine_id"] = engineId;
    return writeAll(values);
}

}
