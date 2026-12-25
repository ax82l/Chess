// test_engine.cpp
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
#include "uci_engine.hpp"
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <thread>
#include <unistd.h>

using namespace chess;

namespace {

std::string g_logPath;

void sleepMs(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

void setMode(const char* mode, const char* seq = nullptr, const char* best = nullptr) {
    setenv("FAKE_ENGINE_MODE", mode, 1);
    setenv("FAKE_ENGINE_LOG", g_logPath.c_str(), 1);
    if (seq) setenv("FAKE_SEQ", seq, 1); else unsetenv("FAKE_SEQ");
    if (best) setenv("FAKE_BESTMOVE", best, 1); else unsetenv("FAKE_BESTMOVE");
    std::remove(g_logPath.c_str());
}

std::unique_ptr<UciEngine> makeEngine() {
    EngineInfo info;
    info.id = "fake";
    info.displayName = "Fake";
    info.path = FAKE_ENGINE_PATH;
    return std::make_unique<UciEngine>(info);
}

std::vector<std::string> readLog() {
    std::vector<std::string> lines;
    std::ifstream in(g_logPath);
    std::string line;
    while (std::getline(in, line)) lines.push_back(line);
    return lines;
}

int indexOfPrefix(const std::vector<std::string>& lines, const std::string& prefix, size_t from = 0) {
    for (size_t i = from; i < lines.size(); i++) if (lines[i].rfind(prefix, 0) == 0) return static_cast<int>(i);
    return -1;
}

long long msSince(std::chrono::steady_clock::time_point start) {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
}

int fdCountOf(const UciEngine& engine) {
    std::string name = engine.info().displayName;
    auto pos = name.find("fds=");
    return pos == std::string::npos ? -1 : std::atoi(name.c_str() + pos + 4);
}

void testHandshakeAndOptions() {
    setMode("normal");
    auto engine = makeEngine();
    CHECK(engine->connect());
    CHECK_EQ(engine->info().options.size(), static_cast<size_t>(2));
    CHECK(engine->status() == EngineSessionStatus::Ready);

    EngineInfo populated = engine->info();
    auto again = std::make_unique<UciEngine>(populated);
    CHECK(again->connect());
    CHECK_EQ(again->info().options.size(), static_cast<size_t>(2));
}

void testStderrRedirectedAndFdsNotInherited() {
    setMode("normal");
    auto alone = makeEngine();
    CHECK(alone->connect());
    CHECK(alone->info().displayName.find("err=/dev/null") != std::string::npos);
    int baseline = fdCountOf(*alone);
    CHECK(baseline > 0);

    auto first = makeEngine();
    CHECK(first->connect());
    auto second = makeEngine();
    CHECK(second->connect());
    CHECK_EQ(fdCountOf(*second), baseline);
    CHECK_EQ(fdCountOf(*first), baseline);
}

void testSigpipeSurvival() {
    setMode("crash_after_uci");
    auto engine = makeEngine();
    bool connected = engine->connect();
    CHECK(connected);
    sleepMs(300);
    for (int i = 0; i < 5; i++) engine->setOption("Hash", "32");
    SearchLimits limits;
    limits.depth = 1;
    engine->setPosition("4k3/8/8/8/8/8/8/4K3 w - - 0 1");
    engine->startSearch(limits);
    CHECK(!engine->isSearching());
    EngineResult result = engine->search(limits);
    CHECK(result.bestMoveUci.empty());
    CHECK(!engine->alive());
    std::printf("survived writes to a dead engine (no SIGPIPE kill)\n");
}

void testCrashMidSearch() {
    setMode("crash_on_go");
    auto engine = makeEngine();
    CHECK(engine->connect());
    SearchLimits limits;
    limits.depth = 3;
    engine->setPosition("4k3/8/8/8/8/8/8/4K3 w - - 0 1");
    EngineResult result = engine->search(limits);
    CHECK(result.bestMoveUci.empty());
    CHECK(engine->status() == EngineSessionStatus::Disconnected);
}

void testSearchGuards() {
    setMode("normal");
    auto engine = makeEngine();
    SearchLimits limits;
    limits.depth = 1;
    auto start = std::chrono::steady_clock::now();
    EngineResult notStarted = engine->search(limits);
    CHECK(notStarted.bestMoveUci.empty());
    CHECK(msSince(start) < 500);

    CHECK(engine->connect());
    engine->setPosition("4k3/8/8/8/8/8/8/4K3 w - - 0 1");
    EngineResult ok = engine->search(limits);
    CHECK_EQ(ok.bestMoveUci, std::string("e2e4"));
    CHECK(engine->status() == EngineSessionStatus::Ready);
}

void testHardTimeout() {
    setMode("hang");
    auto engine = makeEngine();
    CHECK(engine->connect());
    SearchLimits limits;
    limits.depth = 5;
    limits.hardTimeoutMs = 300;
    engine->setPosition("4k3/8/8/8/8/8/8/4K3 w - - 0 1");
    auto start = std::chrono::steady_clock::now();
    EngineResult result = engine->search(limits);
    long long elapsed = msSince(start);
    CHECK(result.bestMoveUci.empty());
    CHECK(elapsed >= 300);
    CHECK(elapsed < 4500);
    CHECK(engine->status() == EngineSessionStatus::Ready);
    CHECK(indexOfPrefix(readLog(), "stop") >= 0);
}

void testStaleBestmoveDiscarded() {
    setMode("delayed", "a2a3 b2b3 c2c3");
    auto engine = makeEngine();
    CHECK(engine->connect());
    SearchLimits limits;
    limits.depth = 1;
    engine->setPosition("4k3/8/8/8/8/8/8/4K3 w - - 0 1");
    engine->startSearch(limits);
    CHECK(engine->isSearching());
    engine->abandonSearch();
    CHECK(!engine->isSearching());
    CHECK(engine->status() == EngineSessionStatus::Ready);

    engine->startSearch(limits);
    CHECK(engine->isSearching());
    std::optional<EngineResult> result;
    for (int i = 0; i < 100 && !result; i++) result = engine->pollSearch(50);
    CHECK(result.has_value());
    if (result) CHECK_EQ(result->bestMoveUci, std::string("b2b3"));
}

void testProtocolOrdering() {
    setMode("normal");
    auto engine = makeEngine();
    CHECK(engine->connect());
    engine->setOption("Hash", "64");
    engine->setPositionWithMoves("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", {"e2e4", "e7e5"});
    SearchLimits limits;
    limits.depth = 2;
    EngineResult first = engine->search(limits);
    CHECK_EQ(first.bestMoveUci, std::string("e2e4"));

    std::vector<std::string> log = readLog();
    int uci = indexOfPrefix(log, "uci");
    int newGame = indexOfPrefix(log, "ucinewgame");
    int setoption = indexOfPrefix(log, "setoption name Hash value 64");
    int ready = indexOfPrefix(log, "isready");
    int position = indexOfPrefix(log, "position fen ");
    int go = indexOfPrefix(log, "go");
    CHECK(uci >= 0 && setoption > uci && newGame > setoption && ready > newGame && position > ready && go > position);
    if (position >= 0) {
        CHECK_EQ(log[position], std::string("position fen rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1 moves e2e4 e7e5"));
    }
    CHECK_EQ(indexOfPrefix(log, "ucinewgame", static_cast<size_t>(newGame) + 1), -1);

    int goCountBefore = 0;
    for (const std::string& l : log) if (l.rfind("go", 0) == 0) goCountBefore++;
    engine->search(limits);
    log = readLog();
    int goCountAfter = 0, newGames = 0;
    for (const std::string& l : log) {
        if (l.rfind("go", 0) == 0) goCountAfter++;
        if (l == "ucinewgame") newGames++;
    }
    CHECK_EQ(goCountAfter, goCountBefore + 1);
    CHECK_EQ(newGames, 1);

    engine->markNewGame();
    engine->search(limits);
    newGames = 0;
    for (const std::string& l : readLog()) if (l == "ucinewgame") newGames++;
    CHECK_EQ(newGames, 2);
}

void testInfoParsing() {
    setMode("infoheavy");
    auto engine = makeEngine();
    CHECK(engine->connect());
    engine->setPosition("4k3/8/8/8/8/8/8/4K3 w - - 0 1");
    SearchLimits limits;
    limits.depth = 5;
    EngineResult result = engine->search(limits);
    CHECK_EQ(result.bestMoveUci, std::string("e2e4"));
    CHECK_EQ(engine->liveInfo().depth, 5);
    CHECK_EQ(engine->liveInfo().selDepth, 7);
    CHECK(engine->liveInfo().scoreCp.has_value());
    if (engine->liveInfo().scoreCp) CHECK_EQ(*engine->liveInfo().scoreCp, 0.2);

    std::string wdl;
    bool garbageKey = false;
    for (const auto& field : engine->infoFields()) {
        if (field.first == "wdl") wdl = field.second;
        if (field.first == "400" || field.first == "300" || field.first == "e2e4" || field.first == "1") garbageKey = true;
    }
    CHECK_EQ(wdl, std::string("400/300/300"));
    CHECK(!garbageKey);
}

}

int main() {
    g_logPath = "/tmp/chess_fake_engine_" + std::to_string(getpid()) + ".log";
    testHandshakeAndOptions();
    testStderrRedirectedAndFdsNotInherited();
    testSigpipeSurvival();
    testCrashMidSearch();
    testSearchGuards();
    testHardTimeout();
    testStaleBestmoveDiscarded();
    testProtocolOrdering();
    testInfoParsing();
    std::remove(g_logPath.c_str());
    return testing::finish("test_engine");
}
