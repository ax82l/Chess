// puzzle_app.hpp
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
#include <chrono>
#include <optional>
#include <random>
#include <string>
#include "puzzle_bank.hpp"
#include "puzzle_profile.hpp"
#include "puzzle_session.hpp"
#include "puzzle_worker.hpp"

namespace chess::puzzle {

struct ListCursor {
    int index = 0;
    void move(int delta, int count) {
        if (count <= 0) return;
        index = ((index + delta) % count + count) % count;
    }
};

struct PuzzleApp {
    using Clock = std::chrono::steady_clock;

    bool loaded = false;
    PuzzleBank bank;
    PuzzleProfile profile;
    PuzzleSession session;
    PuzzleWorker worker;
    std::mt19937_64 rng{std::random_device{}()};

    std::string profilePath;
    std::string bankPath;

    ListCursor setupList;
    ListCursor actionList;
    bool actionFocused = false;
    int statsScroll = 0;
    bool statsAtExit = false;

    std::optional<AttemptResult> lastResult;
    PriorResult priorStatus = PriorResult::None;
    bool widened = false;
    std::string lastPuzzleId;
    bool awaitingPuzzle = false;
    bool bankDirty = false;
    bool savedWhiteAtBottom = true;
    Clock::time_point lastBankSave{};
    Clock::time_point lastWorkerCheck{};

    ~PuzzleApp();
};

void loadPuzzleData(PuzzleApp& app, const std::string& exeDir);
bool startNextPuzzle(PuzzleApp& app, PuzzleApp::Clock::time_point now);
void pumpPuzzles(PuzzleApp& app, PuzzleApp::Clock::time_point now, bool inPuzzleContext);
void savePuzzleData(PuzzleApp& app);
void resetPuzzleProgress(PuzzleApp& app);
void refreshWorker(PuzzleApp& app);
void widenWantedRange(PuzzleApp& app);
std::string workerStatusLine(const PuzzleApp& app);
std::vector<std::string> generatorReport(const PuzzleApp& app);
int unattemptedNear(const PuzzleApp& app);
std::vector<std::string> puzzleStatsLines(const PuzzleApp& app);
std::string ratingText(const glicko2::Rating& rating);
std::string sparkline(const std::vector<int>& values, size_t width);

}
