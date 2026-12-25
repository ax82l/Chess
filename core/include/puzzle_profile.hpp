// puzzle_profile.hpp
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
#include <map>
#include <string>
#include <vector>
#include "glicko2.hpp"
#include "puzzle_types.hpp"

namespace chess::puzzle {

enum class DifficultyMode { Easiest, Easier, Normal, Harder, Hardest };

constexpr int DIFFICULTY_MODE_COUNT = 5;

int difficultyOffset(DifficultyMode mode);
std::string difficultyLabel(DifficultyMode mode);

enum class PriorResult { None, Solved, Failed };

constexpr size_t HISTORY_CAP = 60;
constexpr size_t RECENT_CAP = 40;

struct PuzzleProfile {
    glicko2::Rating rating;
    int solved = 0;
    int failed = 0;
    int streak = 0;
    int bestStreak = 0;
    int peak = 0;
    long long totalSeconds = 0;
    std::vector<int> history;
    std::vector<std::string> recent;
    std::map<std::string, char> attempted;
    int themeSolved[THEME_COUNT] = {};
    int themeTotal[THEME_COUNT] = {};
    DifficultyMode difficulty = DifficultyMode::Normal;
    int themeFilter = -1;
    bool backgroundGeneration = false;

    int attempts() const { return solved + failed; }
    PriorResult priorOf(const std::string& id) const;
    int shownRating() const { return static_cast<int>(rating.rating + 0.5); }
    double targetRating() const;
    void reset();
};

struct AttemptResult {
    int playerBefore = 0;
    int playerAfter = 0;
    int puzzleBefore = 0;
    int puzzleAfter = 0;
    bool success = false;
    bool counted = true;
};

AttemptResult applyAttempt(PuzzleProfile& profile, Puzzle& puzzle, bool success, int seconds);
void rememberPuzzle(PuzzleProfile& profile, const std::string& id);

std::string puzzleProfilePath();
std::string puzzleBankPath();
bool loadProfile(PuzzleProfile& profile, const std::string& path);
bool saveProfile(const PuzzleProfile& profile, const std::string& path);

}
