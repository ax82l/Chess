// test_clock.cpp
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
#include "test_framework.hpp"
#include "time_control.hpp"

using namespace chess;
using std::chrono::milliseconds;
using std::chrono::seconds;

namespace {

TimeControlConfig timedConfig(int presetIndex) {
    TimeControlConfig config;
    config.timed = true;
    config.sameForBoth = true;
    config.white.presetIndex = presetIndex;
    config.black.presetIndex = presetIndex;
    return config;
}

TimeControlConfig customConfig(long long minutes, long long incrementSec) {
    TimeControlConfig config;
    config.timed = true;
    config.sameForBoth = true;
    config.white.presetIndex = -1;
    config.white.customMinutes = minutes;
    config.white.customIncrementSec = incrementSec;
    config.black = config.white;
    return config;
}

void testCountdownAndPause() {
    GameClock clock;
    auto t0 = GameClock::TimePoint{} + seconds(1000);
    clock.configure(timedConfig(4), Color::WHITE, t0);
    CHECK(clock.enabled());
    CHECK(clock.running());
    CHECK_EQ(clock.remainingMs(Color::WHITE, t0), 300000LL);
    CHECK_EQ(clock.remainingMs(Color::WHITE, t0 + seconds(10)), 290000LL);
    CHECK_EQ(clock.remainingMs(Color::BLACK, t0 + seconds(10)), 300000LL);

    clock.pause(t0 + seconds(10));
    CHECK(!clock.running());
    CHECK_EQ(clock.remainingMs(Color::WHITE, t0 + seconds(500)), 290000LL);
    clock.resume(t0 + seconds(500));
    CHECK_EQ(clock.remainingMs(Color::WHITE, t0 + seconds(505)), 285000LL);
}

void testIncrementAndTurnSwitch() {
    GameClock clock;
    auto t0 = GameClock::TimePoint{} + seconds(1000);
    clock.configure(timedConfig(5), Color::WHITE, t0);
    CHECK_EQ(clock.incrementMs(Color::WHITE), 3000LL);

    clock.onMoveMade(Color::WHITE, t0 + seconds(10));
    CHECK(clock.turn() == Color::BLACK);
    CHECK_EQ(clock.remainingMs(Color::WHITE, t0 + seconds(10)), 293000LL);
    CHECK_EQ(clock.remainingMs(Color::WHITE, t0 + seconds(60)), 293000LL);
    CHECK_EQ(clock.remainingMs(Color::BLACK, t0 + seconds(14)), 296000LL);

    clock.onMoveMade(Color::BLACK, t0 + seconds(14));
    CHECK(clock.turn() == Color::WHITE);
    CHECK_EQ(clock.remainingMs(Color::BLACK, t0 + seconds(14)), 299000LL);
}

void testFlag() {
    GameClock clock;
    auto t0 = GameClock::TimePoint{} + seconds(1000);
    clock.configure(timedConfig(0), Color::WHITE, t0);
    CHECK(!clock.hasFlagged(t0 + seconds(59)));
    CHECK(clock.hasFlagged(t0 + seconds(60)));
    CHECK(clock.hasFlagged(t0 + seconds(100)));
    CHECK_EQ(clock.remainingMs(Color::WHITE, t0 + seconds(100)), 0LL);

    clock.pause(t0 + seconds(100));
    CHECK(!clock.hasFlagged(t0 + seconds(200)));
    CHECK_EQ(clock.remainingMs(Color::WHITE, t0 + seconds(200)), 0LL);

    GameClock plus;
    plus.configure(customConfig(1, 5), Color::WHITE, t0);
    plus.onMoveMade(Color::WHITE, t0 + seconds(70));
    CHECK_EQ(plus.remainingMs(Color::WHITE, t0 + seconds(70)), 5000LL);
}

void testSnapshotRestoreIsPreIncrement() {
    GameClock clock;
    auto t0 = GameClock::TimePoint{} + seconds(1000);
    clock.configure(timedConfig(5), Color::WHITE, t0);

    ClockSnapshot before = clock.snapshot(t0 + seconds(10));
    CHECK_EQ(before.whiteMs, 290000LL);
    CHECK_EQ(before.blackMs, 300000LL);

    clock.onMoveMade(Color::WHITE, t0 + seconds(10));
    CHECK_EQ(clock.remainingMs(Color::WHITE, t0 + seconds(10)), 293000LL);

    clock.restore(before, Color::WHITE, t0 + seconds(11));
    CHECK(clock.turn() == Color::WHITE);
    CHECK_EQ(clock.remainingMs(Color::WHITE, t0 + seconds(11)), 290000LL);
    CHECK_EQ(clock.remainingMs(Color::BLACK, t0 + seconds(11)), 300000LL);
    CHECK_EQ(clock.remainingMs(Color::WHITE, t0 + seconds(16)), 285000LL);
}

void testDisabledClock() {
    GameClock clock;
    TimeControlConfig untimed;
    clock.configure(untimed, Color::WHITE, GameClock::TimePoint{});
    CHECK(!clock.enabled());
    CHECK(!clock.hasFlagged(GameClock::TimePoint{} + seconds(100000)));
    CHECK_EQ(clock.remainingMs(Color::WHITE, GameClock::TimePoint{}), 0LL);
}

void testFormatting() {
    CHECK_EQ(formatClockMs(300000), std::string("5:00"));
    CHECK_EQ(formatClockMs(19500), std::string("0:19.5"));
    CHECK_EQ(formatClockMs(0), std::string("0:00.0"));
    CHECK_EQ(formatClockMs(3723000), std::string("1:02:03"));
}

}

int main() {
    testCountdownAndPause();
    testIncrementAndTurnSwitch();
    testFlag();
    testSnapshotRestoreIsPreIncrement();
    testDisabledClock();
    testFormatting();
    return testing::finish("test_clock");
}
