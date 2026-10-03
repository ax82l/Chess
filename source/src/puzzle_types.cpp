// puzzle_types.cpp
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
#include "puzzle_types.hpp"
#include <sstream>

namespace chess::puzzle {

namespace {

struct ThemeInfo {
    const char* id;
    const char* label;
};

const ThemeInfo THEME_INFO[THEME_COUNT] = {
    {"mate", "Mate"},
    {"mateIn1", "Mate in 1"},
    {"mateIn2", "Mate in 2"},
    {"mateIn3", "Mate in 3"},
    {"mateIn4", "Mate in 4"},
    {"mateIn5", "Mate in 5"},
    {"backRankMate", "Back rank mate"},
    {"smotheredMate", "Smothered mate"},
    {"fork", "Fork"},
    {"pin", "Pin"},
    {"skewer", "Skewer"},
    {"discoveredAttack", "Discovered attack"},
    {"doubleCheck", "Double check"},
    {"hangingPiece", "Hanging piece"},
    {"trappedPiece", "Trapped piece"},
    {"sacrifice", "Sacrifice"},
    {"deflection", "Deflection"},
    {"intermezzo", "Intermezzo"},
    {"capturingDefender", "Capturing the defender"},
    {"quietMove", "Quiet move"},
    {"promotion", "Promotion"},
    {"underPromotion", "Underpromotion"},
    {"advancedPawn", "Advanced pawn"},
    {"enPassant", "En passant"},
    {"castling", "Castling"},
    {"attackingF2F7", "Attacking f2 or f7"},
    {"kingsideAttack", "Kingside attack"},
    {"queensideAttack", "Queenside attack"},
    {"equality", "Equality"},
    {"advantage", "Advantage"},
    {"crushing", "Crushing"},
    {"opening", "Opening"},
    {"middlegame", "Middlegame"},
    {"endgame", "Endgame"},
    {"pawnEndgame", "Pawn endgame"},
    {"rookEndgame", "Rook endgame"},
    {"bishopEndgame", "Bishop endgame"},
    {"knightEndgame", "Knight endgame"},
    {"queenEndgame", "Queen endgame"},
    {"oneMove", "One-move puzzle"},
    {"short", "Short"},
    {"long", "Long"},
    {"veryLong", "Very long"},
};

}

std::string themeId(Theme t) { return THEME_INFO[static_cast<int>(t)].id; }
std::string themeLabel(Theme t) { return THEME_INFO[static_cast<int>(t)].label; }

bool themeFromId(const std::string& id, Theme& out) {
    for (int i = 0; i < THEME_COUNT; i++) {
        if (id == THEME_INFO[i].id) {
            out = static_cast<Theme>(i);
            return true;
        }
    }
    return false;
}

std::vector<Theme> themesIn(uint64_t mask) {
    std::vector<Theme> result;
    for (int i = 0; i < THEME_COUNT; i++) {
        if (mask & (1ULL << i)) result.push_back(static_cast<Theme>(i));
    }
    return result;
}

std::string themesToString(uint64_t mask) {
    std::string s;
    for (Theme t : themesIn(mask)) {
        if (!s.empty()) s += ',';
        s += themeId(t);
    }
    return s;
}

uint64_t themesFromString(const std::string& text) {
    uint64_t mask = 0;
    std::stringstream ss(text);
    std::string item;
    while (std::getline(ss, item, ',')) {
        Theme t;
        if (themeFromId(item, t)) mask |= themeBit(t);
    }
    return mask;
}

std::vector<Theme> selectableThemes() {
    return {
        Theme::Mate, Theme::MateIn1, Theme::MateIn2, Theme::MateIn3,
        Theme::BackRankMate, Theme::SmotheredMate,
        Theme::Fork, Theme::Pin, Theme::Skewer, Theme::DiscoveredAttack, Theme::DoubleCheck,
        Theme::HangingPiece, Theme::TrappedPiece, Theme::Sacrifice, Theme::Deflection,
        Theme::Intermezzo, Theme::CapturingDefender, Theme::QuietMove,
        Theme::Promotion, Theme::UnderPromotion, Theme::AdvancedPawn, Theme::EnPassant,
        Theme::Equality, Theme::Opening, Theme::Middlegame, Theme::Endgame,
        Theme::PawnEndgame, Theme::RookEndgame, Theme::Short, Theme::Long, Theme::VeryLong
    };
}

std::string makePuzzleId(const std::string& fen, const std::vector<std::string>& moves) {
    uint64_t h = 1469598103934665603ULL;
    auto mix = [&h](const std::string& s) {
        for (unsigned char c : s) {
            h ^= c;
            h *= 1099511628211ULL;
        }
        h ^= 0xFF;
        h *= 1099511628211ULL;
    };
    mix(fen);
    for (const auto& m : moves) mix(m);
    static const char* alphabet = "0123456789abcdefghijklmnopqrstuvwxyz";
    std::string id;
    for (int i = 0; i < 6; i++) {
        id += alphabet[h % 36];
        h /= 36;
    }
    return id;
}

}
