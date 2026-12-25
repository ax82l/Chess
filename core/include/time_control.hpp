// time_control.hpp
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
#include <array>
#include <chrono>
#include <string>
#include <vector>
#include "chess_types.hpp"

namespace chess {

constexpr long long kMinCustomMinutes = 1;
constexpr long long kMaxCustomMinutes = 100000;
constexpr long long kMinCustomIncrementSec = 0;
constexpr long long kMaxCustomIncrementSec = 100000;

struct TimePreset {
    std::string category;
    int minutes = 0;
    int incrementSec = 0;
};

const std::vector<TimePreset>& timePresets();

struct SideTimeSetting {
    int presetIndex = 6;
    long long customMinutes = 10;
    long long customIncrementSec = 0;

    bool isCustom() const { return presetIndex < 0; }
    long long baseMs() const;
    long long incrementMs() const;
    std::string label() const;
};

void cycleTimeSetting(SideTimeSetting& setting, int direction);
void adjustCustomMinutes(SideTimeSetting& setting, long long delta);
void adjustCustomIncrement(SideTimeSetting& setting, long long delta);

struct TimeControlConfig {
    bool timed = false;
    bool sameForBoth = true;
    SideTimeSetting white;
    SideTimeSetting black;

    bool unlimited() const { return !timed; }
    const SideTimeSetting& forSide(Color side) const {
        return (sameForBoth || side == Color::WHITE) ? white : black;
    }
    std::string summary() const;
};

enum class TimeControlRow {
    Clock,
    Sides,
    WhitePreset,
    WhiteMinutes,
    WhiteIncrement,
    BlackPreset,
    BlackMinutes,
    BlackIncrement,
    Exit
};

std::vector<TimeControlRow> timeControlRows(const TimeControlConfig& config);

struct ClockSnapshot {
    long long whiteMs = 0;
    long long blackMs = 0;
};

class GameClock {
public:
    using TimePoint = std::chrono::steady_clock::time_point;

    bool enabled() const { return enabled_; }
    bool running() const { return running_; }
    Color turn() const { return turn_; }

    void configure(const TimeControlConfig& config, Color sideToMove, TimePoint now);
    void disable();

    long long remainingMs(Color side, TimePoint now) const;
    long long incrementMs(Color side) const;

    void pause(TimePoint now);
    void resume(TimePoint now);

    void onMoveMade(Color mover, TimePoint now);

    ClockSnapshot snapshot(TimePoint now) const;
    void restore(const ClockSnapshot& snapshot, Color sideToMove, TimePoint now);

    bool hasFlagged(TimePoint now) const;

private:
    static size_t indexOf(Color side) { return side == Color::BLACK ? 1 : 0; }
    void settle(TimePoint now);

    bool enabled_ = false;
    bool running_ = false;
    Color turn_ = Color::WHITE;
    std::array<long long, 2> remaining_{0, 0};
    std::array<long long, 2> increment_{0, 0};
    TimePoint turnStart_{};
};

std::string formatClockMs(long long ms);
std::string formatIncrementMs(long long ms);

}
