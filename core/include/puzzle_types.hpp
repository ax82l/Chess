// puzzle_types.hpp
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
#include <cstdint>
#include <string>
#include <vector>
#include "glicko2.hpp"

namespace chess::puzzle {

enum class Theme : int {
    Mate, MateIn1, MateIn2, MateIn3, MateIn4, MateIn5,
    BackRankMate, SmotheredMate,
    Fork, Pin, Skewer, DiscoveredAttack, DoubleCheck,
    HangingPiece, TrappedPiece, Sacrifice, Deflection, Intermezzo, CapturingDefender,
    QuietMove, Promotion, UnderPromotion, AdvancedPawn, EnPassant, Castling,
    AttackingF2F7, KingsideAttack, QueensideAttack,
    Equality, Advantage, Crushing,
    Opening, Middlegame, Endgame,
    PawnEndgame, RookEndgame, BishopEndgame, KnightEndgame, QueenEndgame,
    OneMove, Short, Long, VeryLong,
    Count
};

constexpr int THEME_COUNT = static_cast<int>(Theme::Count);

constexpr uint64_t themeBit(Theme t) { return 1ULL << static_cast<int>(t); }

inline bool hasTheme(uint64_t mask, Theme t) { return (mask & themeBit(t)) != 0; }

std::string themeId(Theme t);
std::string themeLabel(Theme t);
bool themeFromId(const std::string& id, Theme& out);
std::vector<Theme> themesIn(uint64_t mask);
std::string themesToString(uint64_t mask);
uint64_t themesFromString(const std::string& text);
std::vector<Theme> selectableThemes();

constexpr int MIN_PUZZLE_RATING = 400;
constexpr int MAX_PUZZLE_RATING = 3000;

struct Puzzle {
    std::string id;
    std::string fen;
    std::vector<std::string> moves;
    uint64_t themes = 0;
    glicko2::Rating rating;
    int plays = 0;

    int solverMoveCount() const { return static_cast<int>(moves.size()) / 2; }
    bool isMate() const { return hasTheme(themes, Theme::Mate); }
    bool valid() const { return !id.empty() && !fen.empty() && moves.size() >= 2 && moves.size() % 2 == 0; }
};

std::string makePuzzleId(const std::string& fen, const std::vector<std::string>& moves);

}
