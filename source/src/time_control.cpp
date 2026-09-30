// time_control.cpp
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
#include "time_control.hpp"
#include "number_format.hpp"
#include <algorithm>

namespace chess {

const std::vector<TimePreset>& timePresets() {
    static const std::vector<TimePreset> presets = {
        {"Bullet", 1, 0},
        {"Bullet", 2, 1},
        {"Blitz", 3, 0},
        {"Blitz", 3, 2},
        {"Blitz", 5, 0},
        {"Blitz", 5, 3},
        {"Rapid", 10, 0},
        {"Rapid", 10, 5},
        {"Rapid", 15, 10},
    };
    return presets;
}

namespace {

const TimePreset& presetAt(int index) {
    const auto& presets = timePresets();
    int clamped = std::clamp(index, 0, static_cast<int>(presets.size()) - 1);
    return presets[static_cast<size_t>(clamped)];
}

}

long long SideTimeSetting::baseMs() const {
    if (isCustom()) return customMinutes * 60000LL;
    return static_cast<long long>(presetAt(presetIndex).minutes) * 60000LL;
}

long long SideTimeSetting::incrementMs() const {
    if (isCustom()) return customIncrementSec * 1000LL;
    return static_cast<long long>(presetAt(presetIndex).incrementSec) * 1000LL;
}

std::string SideTimeSetting::label() const {
    if (isCustom()) {
        return "Custom " + withThousands(customMinutes) + "+" + withThousands(customIncrementSec);
    }
    const TimePreset& preset = presetAt(presetIndex);
    return preset.category + " " + std::to_string(preset.minutes) + "+" + std::to_string(preset.incrementSec);
}

void cycleTimeSetting(SideTimeSetting& setting, int direction) {
    int count = static_cast<int>(timePresets().size());
    int position = setting.isCustom() ? count : std::clamp(setting.presetIndex, 0, count - 1);
    int slots = count + 1;
    int previous = position;
    position = ((position + direction) % slots + slots) % slots;
    if (position == count && previous < count) {
        setting.customMinutes = presetAt(previous).minutes;
        setting.customIncrementSec = presetAt(previous).incrementSec;
    }
    setting.presetIndex = (position == count) ? -1 : position;
}

void adjustCustomMinutes(SideTimeSetting& setting, long long delta) {
    setting.customMinutes = std::clamp(setting.customMinutes + delta, kMinCustomMinutes, kMaxCustomMinutes);
}

void adjustCustomIncrement(SideTimeSetting& setting, long long delta) {
    setting.customIncrementSec = std::clamp(setting.customIncrementSec + delta, kMinCustomIncrementSec, kMaxCustomIncrementSec);
}

std::string TimeControlConfig::summary() const {
    if (unlimited()) return "Unlimited";
    if (sameForBoth) return white.label();
    return "White " + white.label() + " / Black " + black.label();
}

std::vector<TimeControlRow> timeControlRows(const TimeControlConfig& config) {
    std::vector<TimeControlRow> rows;
    rows.push_back(TimeControlRow::Clock);
    if (config.timed) {
        rows.push_back(TimeControlRow::Sides);
        rows.push_back(TimeControlRow::WhitePreset);
        if (config.white.isCustom()) {
            rows.push_back(TimeControlRow::WhiteMinutes);
            rows.push_back(TimeControlRow::WhiteIncrement);
        }
        if (!config.sameForBoth) {
            rows.push_back(TimeControlRow::BlackPreset);
            if (config.black.isCustom()) {
                rows.push_back(TimeControlRow::BlackMinutes);
                rows.push_back(TimeControlRow::BlackIncrement);
            }
        }
    }
    rows.push_back(TimeControlRow::Exit);
    return rows;
}

void GameClock::configure(const TimeControlConfig& config, Color sideToMove, TimePoint now) {
    enabled_ = config.timed;
    running_ = config.timed;
    turn_ = (sideToMove == Color::BLACK) ? Color::BLACK : Color::WHITE;
    turnStart_ = now;
    if (!enabled_) {
        remaining_ = {0, 0};
        increment_ = {0, 0};
        return;
    }
    const SideTimeSetting& white = config.forSide(Color::WHITE);
    const SideTimeSetting& black = config.forSide(Color::BLACK);
    remaining_[indexOf(Color::WHITE)] = white.baseMs();
    remaining_[indexOf(Color::BLACK)] = black.baseMs();
    increment_[indexOf(Color::WHITE)] = white.incrementMs();
    increment_[indexOf(Color::BLACK)] = black.incrementMs();
}

void GameClock::disable() {
    enabled_ = false;
    running_ = false;
    remaining_ = {0, 0};
    increment_ = {0, 0};
}

long long GameClock::remainingMs(Color side, TimePoint now) const {
    if (!enabled_) return 0;
    long long value = remaining_[indexOf(side)];
    if (running_ && side == turn_) {
        value -= std::chrono::duration_cast<std::chrono::milliseconds>(now - turnStart_).count();
    }
    return std::max(0LL, value);
}

long long GameClock::incrementMs(Color side) const {
    return enabled_ ? increment_[indexOf(side)] : 0;
}

void GameClock::settle(TimePoint now) {
    if (!running_) return;
    long long elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - turnStart_).count();
    long long& mine = remaining_[indexOf(turn_)];
    mine = std::max(0LL, mine - std::max(0LL, elapsed));
    turnStart_ = now;
}

void GameClock::pause(TimePoint now) {
    if (!enabled_ || !running_) return;
    settle(now);
    running_ = false;
}

void GameClock::resume(TimePoint now) {
    if (!enabled_ || running_) return;
    running_ = true;
    turnStart_ = now;
}

void GameClock::onMoveMade(Color mover, TimePoint now) {
    if (!enabled_) return;
    if (running_ && turn_ == mover) settle(now);
    remaining_[indexOf(mover)] += increment_[indexOf(mover)];
    turn_ = opposite(mover);
    turnStart_ = now;
}

ClockSnapshot GameClock::snapshot(TimePoint now) const {
    return ClockSnapshot{remainingMs(Color::WHITE, now), remainingMs(Color::BLACK, now)};
}

void GameClock::restore(const ClockSnapshot& snap, Color sideToMove, TimePoint now) {
    if (!enabled_) return;
    remaining_[indexOf(Color::WHITE)] = snap.whiteMs;
    remaining_[indexOf(Color::BLACK)] = snap.blackMs;
    turn_ = (sideToMove == Color::BLACK) ? Color::BLACK : Color::WHITE;
    turnStart_ = now;
}

bool GameClock::hasFlagged(TimePoint now) const {
    return enabled_ && running_ && remainingMs(turn_, now) <= 0;
}

std::string formatClockMs(long long ms) {
    if (ms < 0) ms = 0;
    if (ms < 20000) {
        long long tenths = (ms + 99) / 100;
        long long seconds = tenths / 10;
        long long fraction = tenths % 10;
        std::string secondsText = (seconds < 10 ? "0" : "") + std::to_string(seconds);
        return "0:" + secondsText + "." + std::to_string(fraction);
    }
    long long total = (ms + 999) / 1000;
    long long hours = total / 3600;
    long long minutes = (total % 3600) / 60;
    long long seconds = total % 60;
    std::string secondsText = (seconds < 10 ? "0" : "") + std::to_string(seconds);
    if (hours > 0) {
        std::string minutesText = (minutes < 10 ? "0" : "") + std::to_string(minutes);
        return withThousands(hours) + ":" + minutesText + ":" + secondsText;
    }
    return std::to_string(minutes) + ":" + secondsText;
}

std::string formatIncrementMs(long long ms) {
    return "+" + withThousands(ms / 1000) + "s";
}

}
