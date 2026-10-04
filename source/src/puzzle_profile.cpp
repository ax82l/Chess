// puzzle_profile.cpp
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
#include "puzzle_profile.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <climits>
#include <fstream>
#include <map>
#include <sstream>
#include "durable_file.hpp"
#include <unistd.h>

namespace chess::puzzle {

int difficultyOffset(DifficultyMode mode) {
    switch (mode) {
        case DifficultyMode::Easiest: return -400;
        case DifficultyMode::Easier: return -200;
        case DifficultyMode::Normal: return 0;
        case DifficultyMode::Harder: return 200;
        case DifficultyMode::Hardest: return 400;
    }
    return 0;
}

std::string difficultyLabel(DifficultyMode mode) {
    switch (mode) {
        case DifficultyMode::Easiest: return "Easiest";
        case DifficultyMode::Easier: return "Easier";
        case DifficultyMode::Normal: return "Normal";
        case DifficultyMode::Harder: return "Harder";
        case DifficultyMode::Hardest: return "Hardest";
    }
    return "Normal";
}

double PuzzleProfile::targetRating() const {
    return std::clamp(rating.rating + difficultyOffset(difficulty), static_cast<double>(MIN_PUZZLE_RATING),
                      static_cast<double>(MAX_PUZZLE_RATING));
}

PriorResult PuzzleProfile::priorOf(const std::string& id) const {
    auto it = attempted.find(id);
    if (it == attempted.end()) return PriorResult::None;
    return it->second == 'S' ? PriorResult::Solved : PriorResult::Failed;
}

void PuzzleProfile::reset() {
    DifficultyMode keepDifficulty = difficulty;
    int keepTheme = themeFilter;
    bool keepBackground = backgroundGeneration;
    *this = PuzzleProfile{};
    difficulty = keepDifficulty;
    themeFilter = keepTheme;
    backgroundGeneration = keepBackground;
}

AttemptResult applyAttempt(PuzzleProfile& profile, Puzzle& puzzle, bool success, int seconds) {
    AttemptResult result;
    result.success = success;
    result.playerBefore = profile.shownRating();
    result.puzzleBefore = static_cast<int>(puzzle.rating.rating + 0.5);
    result.playerAfter = result.playerBefore;
    result.puzzleAfter = result.puzzleBefore;

    if (profile.attempted.count(puzzle.id)) {
        result.counted = false;
        result.success = (profile.attempted[puzzle.id] == 'S');
        return result;
    }
    profile.attempted[puzzle.id] = success ? 'S' : 'F';

    const glicko2::Rating playerBefore = profile.rating;
    const glicko2::Rating puzzleBefore = puzzle.rating;
    const double score = success ? 1.0 : 0.0;

    glicko2::Rating newPlayer = glicko2::update(playerBefore, {glicko2::Outcome{puzzleBefore, score}});
    glicko2::Rating newPuzzle = glicko2::update(puzzleBefore, {glicko2::Outcome{playerBefore, 1.0 - score}});
    auto finite = [](const glicko2::Rating& r) {
        return std::isfinite(r.rating) && std::isfinite(r.deviation) && std::isfinite(r.volatility);
    };
    if (!finite(newPlayer)) newPlayer = finite(playerBefore) ? playerBefore : glicko2::Rating{};
    if (!finite(newPuzzle)) newPuzzle = finite(puzzleBefore) ? puzzleBefore : glicko2::Rating{};

    newPlayer.rating = std::clamp(newPlayer.rating, static_cast<double>(MIN_PUZZLE_RATING), static_cast<double>(MAX_PUZZLE_RATING));
    newPuzzle.rating = std::clamp(newPuzzle.rating, static_cast<double>(MIN_PUZZLE_RATING), static_cast<double>(MAX_PUZZLE_RATING));
    newPuzzle.deviation = std::min(newPuzzle.deviation, 250.0);

    profile.rating = newPlayer;
    puzzle.rating = newPuzzle;
    puzzle.plays++;

    if (success) {
        profile.solved++;
        profile.streak++;
        profile.bestStreak = std::max(profile.bestStreak, profile.streak);
    } else {
        profile.failed++;
        profile.streak = 0;
    }
    profile.totalSeconds += std::max(0, seconds);
    profile.peak = std::max(profile.peak, profile.shownRating());
    profile.history.push_back(profile.shownRating());
    if (profile.history.size() > HISTORY_CAP) profile.history.erase(profile.history.begin());

    for (Theme t : themesIn(puzzle.themes)) {
        int i = static_cast<int>(t);
        profile.themeTotal[i]++;
        if (success) profile.themeSolved[i]++;
    }

    result.playerAfter = profile.shownRating();
    result.puzzleAfter = static_cast<int>(puzzle.rating.rating + 0.5);
    return result;
}

void rememberPuzzle(PuzzleProfile& profile, const std::string& id) {
    profile.recent.erase(std::remove(profile.recent.begin(), profile.recent.end(), id), profile.recent.end());
    profile.recent.push_back(id);
    if (profile.recent.size() > RECENT_CAP) profile.recent.erase(profile.recent.begin());
}

namespace {

std::string homeFile(const char* name) {
    const char* home = std::getenv("HOME");
    if (!home || std::string(home).empty()) return "";
    return std::string(home) + "/" + name;
}

std::vector<std::string> split(const std::string& s, char sep) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : s) {
        if (c == sep) {
            if (!cur.empty()) out.push_back(cur);
            cur.clear();
        } else {
            cur += c;
        }
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

double toDouble(const std::string& s, double fallback) {
    char* end = nullptr;
    double v = std::strtod(s.c_str(), &end);
    if (end == s.c_str() || !std::isfinite(v)) return fallback;
    return v;
}

int toInt(const std::string& s, int fallback) {
    char* end = nullptr;
    long long v = std::strtoll(s.c_str(), &end, 10);
    if (end == s.c_str()) return fallback;
    if (v > INT_MAX) return INT_MAX;
    if (v < INT_MIN) return INT_MIN;
    return static_cast<int>(v);
}

}

std::string puzzleProfilePath() { return homeFile(".chess_by_ax82l_puzzle_profile.txt"); }
std::string puzzleBankPath() { return homeFile(".chess_by_ax82l_puzzle_bank.txt"); }

bool loadProfile(PuzzleProfile& profile, const std::string& path) {
    if (path.empty()) return false;
    std::ifstream in(path);
    if (!in.is_open()) return false;
    std::map<std::string, std::string> kv;
    std::string line;
    while (std::getline(in, line)) {
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        kv[line.substr(0, eq)] = line.substr(eq + 1);
    }
    PuzzleProfile p;
    auto get = [&](const char* key) -> const std::string* {
        auto it = kv.find(key);
        return it == kv.end() ? nullptr : &it->second;
    };
    if (auto v = get("rating")) p.rating.rating = std::clamp(toDouble(*v, 1500.0), 100.0, 4000.0);
    if (auto v = get("deviation")) p.rating.deviation = std::clamp(toDouble(*v, 500.0), glicko2::MIN_DEVIATION, glicko2::MAX_DEVIATION);
    if (auto v = get("volatility")) {
        double vol = toDouble(*v, 0.09);
        if (vol > 0.0 && vol < 1.0) p.rating.volatility = vol;
    }
    if (auto v = get("solved")) p.solved = std::max(0, toInt(*v, 0));
    if (auto v = get("failed")) p.failed = std::max(0, toInt(*v, 0));
    if (auto v = get("streak")) p.streak = std::max(0, toInt(*v, 0));
    if (auto v = get("bestStreak")) p.bestStreak = std::max(0, toInt(*v, 0));
    if (auto v = get("peak")) p.peak = std::max(0, toInt(*v, 0));
    if (auto v = get("seconds")) p.totalSeconds = std::max(0, toInt(*v, 0));
    if (auto v = get("difficulty")) p.difficulty = static_cast<DifficultyMode>(std::clamp(toInt(*v, 2), 0, DIFFICULTY_MODE_COUNT - 1));
    if (auto v = get("theme")) {
        Theme t;
        p.themeFilter = themeFromId(*v, t) ? static_cast<int>(t) : -1;
    }
    if (auto v = get("bgGeneration")) p.backgroundGeneration = (*v == "on");
    if (auto v = get("history")) for (const auto& s : split(*v, ',')) p.history.push_back(toInt(s, 0));
    if (p.history.size() > HISTORY_CAP) p.history.erase(p.history.begin(), p.history.end() - HISTORY_CAP);
    if (auto v = get("recent")) p.recent = split(*v, ',');
    if (auto v = get("done")) {
        for (const auto& item : split(*v, ',')) {
            auto colon = item.find(':');
            if (colon == std::string::npos || colon + 2 != item.size()) continue;
            char flag = item[colon + 1];
            if (flag == 'S' || flag == 'F') p.attempted[item.substr(0, colon)] = flag;
        }
    }
    if (p.recent.size() > RECENT_CAP) p.recent.erase(p.recent.begin(), p.recent.end() - RECENT_CAP);
    for (int i = 0; i < THEME_COUNT; i++) {
        if (auto v = get(("ts_" + themeId(static_cast<Theme>(i))).c_str())) {
            auto slash = v->find('/');
            if (slash != std::string::npos) {
                p.themeSolved[i] = std::max(0, toInt(v->substr(0, slash), 0));
                p.themeTotal[i] = std::max(0, toInt(v->substr(slash + 1), 0));
            }
        }
    }
    profile = p;
    return true;
}

bool saveProfile(const PuzzleProfile& p, const std::string& path) {
    if (path.empty()) return false;
    std::string tmp = path + ".tmp." + std::to_string(static_cast<long>(getpid()));
    {
        std::ofstream out(tmp, std::ios::trunc);
        if (!out.is_open()) return false;
        out << "rating=" << p.rating.rating << '\n';
        out << "deviation=" << p.rating.deviation << '\n';
        out << "volatility=" << p.rating.volatility << '\n';
        out << "solved=" << p.solved << '\n';
        out << "failed=" << p.failed << '\n';
        out << "streak=" << p.streak << '\n';
        out << "bestStreak=" << p.bestStreak << '\n';
        out << "peak=" << p.peak << '\n';
        out << "seconds=" << p.totalSeconds << '\n';
        out << "difficulty=" << static_cast<int>(p.difficulty) << '\n';
        out << "theme=" << (p.themeFilter >= 0 ? themeId(static_cast<Theme>(p.themeFilter)) : std::string("any")) << '\n';
        out << "bgGeneration=" << (p.backgroundGeneration ? "on" : "off") << '\n';
        out << "history=";
        for (size_t i = 0; i < p.history.size(); i++) out << (i ? "," : "") << p.history[i];
        out << '\n';
        out << "done=";
        {
            bool firstDone = true;
            for (const auto& kv : p.attempted) {
                out << (firstDone ? "" : ",") << kv.first << ':' << kv.second;
                firstDone = false;
            }
        }
        out << '\n';
        out << "recent=";
        for (size_t i = 0; i < p.recent.size(); i++) out << (i ? "," : "") << p.recent[i];
        out << '\n';
        for (int i = 0; i < THEME_COUNT; i++) {
            if (p.themeTotal[i] > 0) out << "ts_" << themeId(static_cast<Theme>(i)) << '=' << p.themeSolved[i] << '/' << p.themeTotal[i] << '\n';
        }
        out.flush();
        if (!out.good()) {
            out.close();
            std::remove(tmp.c_str());
            return false;
        }
    }
    return commitTempFile(tmp, path);
}

}
