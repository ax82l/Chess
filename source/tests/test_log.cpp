// test_log.cpp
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
#include "app_context.hpp"
#include "command.hpp"
#include "debug_panel.hpp"
#include "game_actions.hpp"
#include "move_utils.hpp"
#include "logger.hpp"
#include "settings_persistence.hpp"
#include "uci_engine.hpp"
#include <cstdlib>
#include <fstream>
#include <set>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>

using namespace chess;

namespace {

std::string g_home;
std::string g_scratch;

std::vector<std::string> readLines(const std::string& path) {
    std::vector<std::string> lines;
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) lines.push_back(line);
    return lines;
}

bool anyContains(const std::vector<std::string>& lines, const std::string& needle) {
    for (const std::string& l : lines) if (l.find(needle) != std::string::npos) return true;
    return false;
}

size_t countContaining(const std::vector<std::string>& lines, const std::string& needle) {
    size_t n = 0;
    for (const std::string& l : lines) if (l.find(needle) != std::string::npos) n++;
    return n;
}

std::string scratch(const std::string& name) {
    std::string path = g_scratch + "/" + name;
    std::remove(path.c_str());
    std::remove((path + ".1").c_str());
    return path;
}

void resetLogger() {
    log::Logger& logger = log::Logger::instance();
    logger.configure(log::Level::Off, "");
    logger.clearMemory();
}

void testLevels() {
    CHECK(log::parseLevel("off") == log::Level::Off);
    CHECK(log::parseLevel("ERROR") == log::Level::Error);
    CHECK(log::parseLevel("Warn") == log::Level::Warn);
    CHECK(log::parseLevel("info") == log::Level::Info);
    CHECK(log::parseLevel("debug") == log::Level::Debug);
    CHECK(log::parseLevel("trace") == log::Level::Trace);
    CHECK(log::parseLevel("5") == log::Level::Trace);
    CHECK(!log::parseLevel("loud").has_value());
    CHECK(!log::parseLevel("").has_value());
    CHECK_EQ(std::string(log::levelName(log::Level::Debug)), std::string("debug"));
    for (int i = 0; i <= 5; i++) {
        auto level = static_cast<log::Level>(i);
        CHECK(log::parseLevel(log::levelName(level)) == level);
    }
}

void testOffWritesNothing() {
    resetLogger();
    log::Logger& logger = log::Logger::instance();
    uint64_t before = logger.totalEntries();
    LOG_ERROR("t", "must not appear");
    CHECK_EQ(logger.totalEntries(), before);
    CHECK(logger.recent(10).empty());
    CHECK(!logger.enabled(log::Level::Error));
    bool evaluated = false;
    auto touch = [&]() { evaluated = true; return 1; };
    LOG_INFO("t", "value " << touch());
    CHECK(!evaluated);
}

void testFileFormatAndFiltering() {
    resetLogger();
    log::Logger& logger = log::Logger::instance();
    std::string path = scratch("format.log");
    CHECK(logger.configure(log::Level::Info, path));
    CHECK(logger.fileOpen());
    CHECK_EQ(logger.filePath(), path);
    LOG_ERROR("alpha", "first " << 1);
    LOG_WARN("beta", "second");
    LOG_INFO("alpha", "third");
    LOG_DEBUG("alpha", "hidden debug");
    LOG_TRACE("alpha", "hidden trace");
    std::vector<std::string> lines = readLines(path);
    CHECK_EQ(lines.size(), static_cast<size_t>(3));
    CHECK(anyContains(lines, "ERROR [alpha] first 1"));
    CHECK(anyContains(lines, "WARN  [beta] second"));
    CHECK(anyContains(lines, "INFO  [alpha] third"));
    CHECK(!anyContains(lines, "hidden"));
    CHECK(lines[0].size() > 24 && lines[0][4] == '-' && lines[0][10] == ' ' && lines[0][13] == ':' && lines[0][19] == '.');

    logger.setLevel(log::Level::Trace);
    LOG_TRACE("alpha", "now visible");
    CHECK(anyContains(readLines(path), "TRACE [alpha] now visible"));

    std::vector<log::Entry> alpha = logger.recent(10, "alpha");
    CHECK_EQ(alpha.size(), static_cast<size_t>(3));
    std::vector<log::Entry> beta = logger.recent(10, "beta");
    CHECK_EQ(beta.size(), static_cast<size_t>(1));
    CHECK_EQ(beta[0].text, std::string("second"));
    std::vector<log::Entry> last2 = logger.recent(2);
    CHECK_EQ(last2.size(), static_cast<size_t>(2));
    CHECK(last2[0].seq < last2[1].seq);
    CHECK_EQ(last2[1].text, std::string("now visible"));

    struct stat st {};
    CHECK(stat(path.c_str(), &st) == 0);
    CHECK((st.st_mode & 0777) == 0600);

    logger.configure(log::Level::Off, "");
    CHECK(!logger.fileOpen());
    LOG_ERROR("alpha", "after off");
    CHECK_EQ(readLines(path).size(), static_cast<size_t>(4));
}

void testSanitizeAndScrub() {
    resetLogger();
    log::Logger& logger = log::Logger::instance();
    std::string path = scratch("sanitize.log");
    logger.configure(log::Level::Trace, path);
    LOG_INFO("t", "line one\nline two\r\x1b[31mred\x07 done");
    std::string longText(5000, 'x');
    LOG_INFO("t", longText);
    LOG_INFO("t", "caf\xc3\xa9");
    std::vector<std::string> lines = readLines(path);
    CHECK_EQ(lines.size(), static_cast<size_t>(3));
    CHECK(lines[0].find('\x1b') == std::string::npos);
    CHECK(lines[0].find('\x07') == std::string::npos);
    CHECK(lines[0].find("line one line two ?[31mred? done") != std::string::npos);
    CHECK(lines[1].size() < 1100);
    CHECK(lines[1].find("...") != std::string::npos);
    CHECK(lines[2].find("caf\xc3\xa9") != std::string::npos);

    const char* home = std::getenv("HOME");
    CHECK(home != nullptr);
    std::string h = home ? home : "";
    CHECK_EQ(logger.scrub(h + "/engines/x"), std::string("~/engines/x"));
    CHECK_EQ(logger.scrub("no home here"), std::string("no home here"));
    LOG_INFO("t", "engine at " << h << "/engines/stockfish");
    CHECK(!anyContains(readLines(path), h));
    CHECK(anyContains(readLines(path), "engine at ~/engines/stockfish"));
    logger.configure(log::Level::Off, "");
}

void testMemoryRingCap() {
    resetLogger();
    log::Logger& logger = log::Logger::instance();
    logger.setLevel(log::Level::Info);
    for (int i = 0; i < 500; i++) LOG_INFO("ring", "n" << i);
    std::vector<log::Entry> all = logger.recent(1000);
    CHECK_EQ(all.size(), log::kMemoryEntries);
    CHECK_EQ(all.back().text, std::string("n499"));
    CHECK_EQ(all.front().text, std::string("n300"));
    logger.clearMemory();
    CHECK(logger.recent(10).empty());
    logger.setLevel(log::Level::Off);
}

void testRotation() {
    resetLogger();
    log::Logger& logger = log::Logger::instance();
    std::string path = scratch("rotate.log");
    CHECK(logger.configure(log::Level::Info, path, 1000));
    for (int i = 0; i < 100; i++) LOG_INFO("rot", "message number " << i << " with some padding text to take space");
    struct stat st {};
    CHECK(stat(path.c_str(), &st) == 0);
    CHECK(st.st_size <= 1000);
    struct stat rotated {};
    CHECK(stat((path + ".1").c_str(), &rotated) == 0);
    CHECK(rotated.st_size > 0);
    std::vector<std::string> current = readLines(path);
    CHECK(!current.empty());
    CHECK(anyContains(current, "message number 99"));
    CHECK_EQ(logger.droppedWrites(), static_cast<uint64_t>(0));
    logger.configure(log::Level::Off, "");

    std::string big = scratch("reopen.log");
    {
        std::ofstream out(big);
        out << std::string(3000, 'a') << "\n";
    }
    CHECK(logger.configure(log::Level::Info, big, 1000));
    LOG_INFO("rot", "fresh");
    struct stat after {};
    CHECK(stat(big.c_str(), &after) == 0);
    CHECK(after.st_size < 200);
    CHECK(stat((big + ".1").c_str(), &after) == 0);
    logger.configure(log::Level::Off, "");
}

void testThreads() {
    resetLogger();
    log::Logger& logger = log::Logger::instance();
    std::string path = scratch("threads.log");
    CHECK(logger.configure(log::Level::Info, path, 4 * 1024 * 1024));
    uint64_t before = logger.totalEntries();
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; t++) {
        threads.emplace_back([t]() {
            for (int i = 0; i < 250; i++) LOG_INFO("thr", "thread " << t << " item " << i);
        });
    }
    for (std::thread& th : threads) th.join();
    CHECK_EQ(logger.totalEntries() - before, static_cast<uint64_t>(1000));
    std::vector<std::string> lines = readLines(path);
    CHECK_EQ(lines.size(), static_cast<size_t>(1000));
    std::set<std::string> distinct;
    for (const std::string& l : lines) {
        size_t at = l.find("[thr] ");
        CHECK(at != std::string::npos);
        if (at != std::string::npos) distinct.insert(l.substr(at));
    }
    CHECK_EQ(distinct.size(), static_cast<size_t>(1000));
    std::vector<log::Entry> tail = logger.recent(log::kMemoryEntries);
    for (size_t i = 1; i < tail.size(); i++) CHECK(tail[i - 1].seq < tail[i].seq);
    logger.configure(log::Level::Off, "");
}

void testCrashNote() {
    resetLogger();
    log::Logger& logger = log::Logger::instance();
    std::string path = scratch("crash.log");
    logger.writeCrashNote(11);
    CHECK(!std::ifstream(path).good());
    logger.configure(log::Level::Info, path);
    LOG_INFO("t", "before");
    logger.writeCrashNote(11);
    logger.writeCrashNote(6);
    logger.writeCrashNote(1);
    logger.writeCrashNote(15);
    std::vector<std::string> lines = readLines(path);
    CHECK_EQ(lines.size(), static_cast<size_t>(5));
    CHECK_EQ(lines[3], std::string("STOPPED by signal 1"));
    CHECK_EQ(lines[4], std::string("STOPPED by signal 15"));
    CHECK_EQ(lines[1], std::string("CRASH caught signal 11"));
    CHECK_EQ(lines[2], std::string("CRASH caught signal 6"));
    logger.configure(log::Level::Off, "");
}

void testUnwritablePath() {
    resetLogger();
    log::Logger& logger = log::Logger::instance();
    CHECK(!logger.configure(log::Level::Info, g_scratch + "/no/such/dir/x.log"));
    CHECK(!logger.fileOpen());
    LOG_INFO("t", "memory still works");
    CHECK_EQ(logger.recent(5).size(), static_cast<size_t>(1));
    logger.configure(log::Level::Off, "");
}

std::unique_ptr<UciEngine> makeFakeEngine() {
    EngineInfo info;
    info.id = "fake";
    info.displayName = "Fake";
    info.path = FAKE_ENGINE_PATH;
    return std::make_unique<UciEngine>(info);
}

void runOneSearch() {
    auto engine = makeFakeEngine();
    CHECK(engine->connect());
    engine->setPosition("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    SearchLimits limits;
    limits.depth = 3;
    EngineResult result = engine->search(limits);
    CHECK_EQ(result.bestMoveUci, std::string("e2e4"));
    engine->quit();
}

void testUciTraceLevels() {
    setenv("FAKE_ENGINE_MODE", "infoheavy", 1);
    unsetenv("FAKE_SEQ");
    unsetenv("FAKE_BESTMOVE");
    setenv("FAKE_ENGINE_LOG", "/dev/null", 1);
    log::Logger& logger = log::Logger::instance();

    resetLogger();
    std::string infoPath = scratch("uci_info.log");
    logger.configure(log::Level::Info, infoPath);
    runOneSearch();
    logger.configure(log::Level::Off, "");
    std::vector<std::string> info = readLines(infoPath);
    CHECK(anyContains(info, "[uci] fake > go depth 3"));
    CHECK(anyContains(info, "[uci] fake < bestmove e2e4"));
    CHECK(anyContains(info, "handshake done"));
    CHECK(!anyContains(info, "position fen"));
    CHECK(!anyContains(info, "< info"));
    CHECK(!anyContains(info, "< readyok"));

    resetLogger();
    std::string debugPath = scratch("uci_debug.log");
    logger.configure(log::Level::Debug, debugPath);
    runOneSearch();
    logger.configure(log::Level::Off, "");
    std::vector<std::string> debug = readLines(debugPath);
    CHECK(anyContains(debug, "[uci] fake > position fen"));
    CHECK(anyContains(debug, "[uci] fake > ucinewgame"));
    CHECK(anyContains(debug, "[uci] fake > isready"));
    CHECK(anyContains(debug, "[uci] fake < readyok"));
    CHECK(anyContains(debug, "[uci] fake < uciok"));
    CHECK(!anyContains(debug, "< info"));
    CHECK(!anyContains(debug, "< option name"));

    resetLogger();
    std::string tracePath = scratch("uci_trace.log");
    logger.configure(log::Level::Trace, tracePath);
    runOneSearch();
    logger.configure(log::Level::Off, "");
    std::vector<std::string> trace = readLines(tracePath);
    CHECK(anyContains(trace, "[uci] fake < option name Hash type spin"));
    CHECK(anyContains(trace, "[uci] fake < id author tests"));
    CHECK(anyContains(trace, "[uci] fake < info depth 5 seldepth 7"));
    CHECK(anyContains(trace, "[uci] fake > setoption") == false);

    std::vector<log::Entry> uciTail = logger.recent(50, "uci");
    CHECK(!uciTail.empty());
    CHECK(countContaining(trace, "< info depth 5") == 1);
    CHECK(countContaining(trace, "skipped") == 1);
}

void testUciFailureIsLogged() {
    setenv("FAKE_ENGINE_MODE", "crash_after_uci", 1);
    setenv("FAKE_ENGINE_LOG", "/dev/null", 1);
    log::Logger& logger = log::Logger::instance();
    resetLogger();
    std::string path = scratch("uci_fail.log");
    logger.configure(log::Level::Info, path);
    auto engine = makeFakeEngine();
    engine->connect();
    sleep(1);
    engine->alive();
    engine->quit();
    logger.configure(log::Level::Off, "");
    CHECK(anyContains(readLines(path), "WARN  [uci] fake:"));
    setenv("FAKE_ENGINE_MODE", "normal", 1);
}

void testStaleBestmoveIsLogged() {
    setenv("FAKE_ENGINE_MODE", "delayed", 1);
    setenv("FAKE_SEQ", "a2a3 b2b3 c2c3 d2d3", 1);
    setenv("FAKE_ENGINE_LOG", "/dev/null", 1);
    log::Logger& logger = log::Logger::instance();
    resetLogger();
    std::string path = scratch("uci_stale.log");
    logger.configure(log::Level::Info, path);
    auto engine = makeFakeEngine();
    CHECK(engine->connect());
    engine->setPosition("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    SearchLimits limits;
    limits.depth = 3;
    engine->startSearch(limits);
    engine->abandonSearch();
    engine->setPosition("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    engine->startSearch(limits);
    for (int i = 0; i < 100 && engine->isSearching(); i++) engine->pollSearch(50);
    engine->quit();
    logger.configure(log::Level::Off, "");
    std::vector<std::string> lines = readLines(path);
    CHECK(anyContains(lines, "search abandoned, 1 stale bestmove(s)"));
    CHECK(anyContains(lines, "discarded a stale bestmove"));
    setenv("FAKE_ENGINE_MODE", "normal", 1);
    unsetenv("FAKE_SEQ");
}

void testPanelContent() {
    resetLogger();
    log::Logger& logger = log::Logger::instance();
    logger.setLevel(log::Level::Info);
    LOG_INFO("game", "ply 1: e4");
    LOG_INFO("uci", "fake > go depth 3");

    AppContext ctx;
    ctx.state = AppState::InGame;
    ctx.board.setStartPosition();
    ctx.debug.panel = true;
    debug::PanelContent pc = debug::buildPanel(ctx, ctx.board, 100, 30);
    CHECK(anyContains(pc.side, "DEBUG  log:info memory"));
    CHECK(anyContains(pc.side, "state In Game PvP"));
    CHECK(anyContains(pc.side, "stm w  hm 0  fm 1"));
    CHECK(anyContains(pc.side, "castle KQkq  ep -"));
    CHECK(anyContains(pc.side, "legal 20  check no"));
    CHECK(anyContains(pc.side, "pending none"));
    CHECK(anyContains(pc.side, "term 100x30"));
    CHECK(anyContains(pc.side, "hash " + debug::fnv1aHex(ctx.board.positionKey())));
    CHECK(anyContains(pc.wide, "FEN rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"));
    CHECK(anyContains(pc.wide, "fake > go depth 3"));
    CHECK(anyContains(pc.wide, "I game: ply 1: e4"));
    for (const std::string& l : pc.side) CHECK(l.size() <= debug::kSideWidth + 20);

    ctx.pending.kind = PendingSearchKind::Hint;
    ctx.pending.serial = 7;
    pc = debug::buildPanel(ctx, ctx.board, 100, 30);
    CHECK(anyContains(pc.side, "pending hint #7"));

    Board other = ctx.board;
    UndoInfo undo;
    other.makeMove(other.generateLegalMoves()[0], undo);
    debug::PanelContent pc2 = debug::buildPanel(ctx, other, 100, 30);
    CHECK(anyContains(pc2.side, "stm b"));
    CHECK(!anyContains(pc2.side, "hash " + debug::fnv1aHex(ctx.board.positionKey())));

    ctx.debug.logLines = 2;
    for (int i = 0; i < 10; i++) LOG_INFO("fill", "entry " << i);
    pc = debug::buildPanel(ctx, ctx.board, 100, 30);
    CHECK(countContaining(pc.wide, "I fill: entry") == 2);
    CHECK(anyContains(pc.wide, "entry 9"));

    logger.setLevel(log::Level::Off);
    logger.clearMemory();
    pc = debug::buildPanel(ctx, ctx.board, 100, 30);
    CHECK(anyContains(pc.wide, "logging is off"));
}

void testPanelEdgeCases() {
    AppContext ctx;
    ctx.debug.panel = true;
    ctx.state = AppState::InEditor;
    ctx.editorBoard.clear();
    debug::PanelContent pc = debug::buildPanel(ctx, ctx.editorBoard, 0, 0);
    CHECK(anyContains(pc.side, "term ?x?"));
    CHECK(!pc.wide.empty());
    ctx.state = AppState::InAnalysis;
    ctx.analysisBoard.setStartPosition();
    pc = debug::buildPanel(ctx, ctx.analysisBoard, 30, 10);
    CHECK(anyContains(pc.side, "ply 0"));
    for (const std::string& l : pc.wide) CHECK(l.size() <= 30 * 4);

    std::string joined;
    debug::PanelContent narrow = debug::buildPanel(ctx, ctx.analysisBoard, 40, 20);
    size_t fenLines = 0;
    for (const std::string& l : narrow.wide) {
        if (l.rfind("FEN ", 0) == 0 || (fenLines > 0 && l.rfind("    ", 0) == 0 && fenLines < 4)) {
            fenLines++;
            joined += l.substr(4);
            CHECK(l.size() <= 38);
        }
    }
    CHECK(fenLines >= 2);
    CHECK(joined.find("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR") != std::string::npos);
    CHECK(joined.find("KQkq - 0 1") != std::string::npos);

    CHECK_EQ(debug::clipToColumns("hello", 10), std::string("hello"));
    CHECK_EQ(debug::clipToColumns("hello world", 5), std::string("hell~"));
    CHECK_EQ(debug::clipToColumns("caf\xc3\xa9 au lait", 4), std::string("caf~"));
    CHECK_EQ(debug::clipToColumns("\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9", 3), std::string("\xc3\xa9\xc3\xa9~"));
    CHECK_EQ(debug::clipToColumns("abc", 0), std::string(""));
    CHECK_EQ(debug::compactCount(999), std::string("999"));
    CHECK_EQ(debug::compactCount(1500), std::string("1.5k"));
    CHECK_EQ(debug::compactCount(2500000), std::string("2.5M"));
    CHECK_EQ(debug::fnv1aHex("").size(), static_cast<size_t>(16));
    CHECK_EQ(debug::fnv1aHex("abc"), debug::fnv1aHex("abc"));
    CHECK(debug::fnv1aHex("abc") != debug::fnv1aHex("abd"));
    CHECK_EQ(debug::fnv1aHex(""), std::string("cbf29ce484222325"));

    std::string footer = debug::footerLine(ctx, 40);
    CHECK(footer.size() <= 40 * 4);
}

void testSettingsPersistence() {
    DebugSettings loaded;
    loaded.panel = true;
    loaded.level = log::Level::Warn;
    std::remove(settingsFilePath().c_str());
    CHECK(!loadDebugSettings(loaded) || true);
    DebugSettings fresh;
    loadDebugSettings(fresh);
    CHECK(!fresh.panel);
    CHECK(fresh.level == log::Level::Off);

    DebugSettings saved;
    saved.panel = true;
    saved.level = log::Level::Trace;
    CHECK(saveDebugSettings(saved));
    DebugSettings again;
    CHECK(loadDebugSettings(again));
    CHECK(again.panel);
    CHECK(again.level == log::Level::Trace);

    std::ofstream(settingsFilePath(), std::ios::app) << "log_level=bogus\n";
    DebugSettings bogus;
    bogus.level = log::Level::Debug;
    loadDebugSettings(bogus);
    CHECK(bogus.level == log::Level::Debug);
    std::remove(settingsFilePath().c_str());
}

void testCommands() {
    resetLogger();
    std::remove(settingsFilePath().c_str());
    log::Logger& logger = log::Logger::instance();
    AppContext ctx;
    CommandRouter router;
    CommandOutcome out;

    CHECK(router.tryHandle("/debug", ctx, out));
    CHECK(out.success);
    CHECK(ctx.debug.panel);
    CHECK(logger.level() == log::Level::Info);
    CHECK(logger.fileOpen());
    CHECK_EQ(logger.filePath(), logger.preferredPath());
    CHECK_EQ(logger.preferredPath(), log::defaultLogPath());
    CHECK_EQ(log::defaultLogPath(), g_home + "/.chess_by_ax82l_debug.log");
    CHECK(out.message.find("~/.chess_by_ax82l_debug.log") != std::string::npos);
    DebugSettings stored;
    loadDebugSettings(stored);
    CHECK(stored.panel);
    CHECK(stored.level == log::Level::Info);

    CHECK(router.tryHandle("/loglevel trace", ctx, out));
    CHECK(out.success);
    CHECK(logger.level() == log::Level::Trace);
    CHECK(router.tryHandle("/loglevel", ctx, out));
    CHECK(out.message.find("trace") != std::string::npos);
    CHECK(router.tryHandle("/loglevel loud", ctx, out));
    CHECK(!out.success);
    CHECK(logger.level() == log::Level::Trace);

    CHECK(router.tryHandle("/log 12", ctx, out));
    CHECK(out.success);
    CHECK_EQ(ctx.debug.logLines, 12);
    CHECK(router.tryHandle("/log 99", ctx, out));
    CHECK(!out.success);
    CHECK_EQ(ctx.debug.logLines, 12);
    CHECK(router.tryHandle("/log nope", ctx, out));
    CHECK(!out.success);
    CHECK(router.tryHandle("/log path", ctx, out));
    CHECK(out.message.find("entries") != std::string::npos);
    CHECK(router.tryHandle("/log clear", ctx, out));
    CHECK(out.success);
    CHECK(logger.recent(10).empty());

    CHECK(router.tryHandle("/debug maybe", ctx, out));
    CHECK(!out.success);
    CHECK(ctx.debug.panel);

    ctx.state = AppState::InGame;
    CHECK(router.tryHandle("/debug off", ctx, out));
    CHECK(out.success);
    CHECK(!ctx.debug.panel);
    CHECK(logger.level() == log::Level::Off);
    CHECK(!logger.fileOpen());
    DebugSettings off;
    off.panel = true;
    off.level = log::Level::Info;
    loadDebugSettings(off);
    CHECK(!off.panel);
    CHECK(off.level == log::Level::Off);

    CHECK(router.tryHandle("/debug on", ctx, out));
    CHECK(ctx.debug.panel);
    CHECK(logger.level() == log::Level::Info);
    CHECK(router.tryHandle("/ll off", ctx, out));
    CHECK(logger.level() == log::Level::Off);
    CHECK(ctx.debug.panel);

    std::vector<std::string> fileLines = readLines(log::defaultLogPath());
    CHECK(anyContains(fileLines, "[debug] developer mode on"));
    CHECK(anyContains(fileLines, "[debug] developer mode off"));
    CHECK(anyContains(fileLines, "[debug] log level set to trace"));

    CHECK(router.tryHandle("/debug", ctx, out));
    CHECK(!ctx.debug.panel);
    CHECK(router.tryHandle("/debug", ctx, out));
    CHECK(ctx.debug.panel);

    for (AppState s : {AppState::MainMenu, AppState::InGame, AppState::InEditor, AppState::InAnalysis, AppState::InPuzzle}) {
        ctx.state = s;
        CHECK(router.tryHandle("/loglevel", ctx, out));
        CHECK(out.success);
    }
    logger.configure(log::Level::Off, "");

    std::string custom = scratch("custom_target.log");
    logger.setPreferredPath(custom);
    CHECK_EQ(logger.preferredPath(), custom);
    CHECK(router.tryHandle("/debug on", ctx, out));
    CHECK_EQ(logger.filePath(), custom);
    CHECK(anyContains(readLines(custom), "developer mode on"));
    logger.setPreferredPath("");
    CHECK_EQ(logger.preferredPath(), log::defaultLogPath());
    logger.configure(log::Level::Off, "");
}

void testGameLogging() {
    resetLogger();
    log::Logger& logger = log::Logger::instance();
    std::string path = scratch("game.log");
    logger.configure(log::Level::Debug, path);
    AppContext ctx;
    CommandRouter router;
    CommandOutcome out;
    CHECK(router.tryHandle("/n", ctx, out));
    CHECK(out.success);
    std::vector<Move> legal = ctx.board.generateLegalMoves();
    for (const Move& m : legal) {
        if (moveToUci(m) == "e2e4") { commitMove(ctx, m, legal); break; }
    }
    CHECK(router.tryHandle("/r", ctx, out));
    refreshGameResult(ctx);
    logger.configure(log::Level::Off, "");
    std::vector<std::string> lines = readLines(path);
    CHECK(anyContains(lines, "[game] new game from editor position"));
    CHECK(anyContains(lines, "[game] ply 1: e4 (e2e4) by white"));
    CHECK(anyContains(lines, "[game] fen after ply 1: rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq"));
    CHECK(anyContains(lines, "[game] black resigned") || anyContains(lines, "[game] white resigned"));
}

}

int main() {
    char tmpl[] = "/tmp/chess_log_test_XXXXXX";
    char* dir = mkdtemp(tmpl);
    if (!dir) { std::fprintf(stderr, "mkdtemp failed\n"); return 1; }
    g_home = dir;
    g_scratch = g_home + "/scratch";
    mkdir(g_scratch.c_str(), 0700);
    setenv("HOME", g_home.c_str(), 1);

    testLevels();
    testOffWritesNothing();
    testFileFormatAndFiltering();
    testSanitizeAndScrub();
    testMemoryRingCap();
    testRotation();
    testThreads();
    testCrashNote();
    testUnwritablePath();
    testUciTraceLevels();
    testUciFailureIsLogged();
    testStaleBestmoveIsLogged();
    testPanelContent();
    testPanelEdgeCases();
    testSettingsPersistence();
    testCommands();
    testGameLogging();

    log::Logger::instance().configure(log::Level::Off, "");
    std::string cleanup = "rm -rf '" + g_home + "'";
    int ignored = std::system(cleanup.c_str());
    (void)ignored;
    return testing::finish("test_log");
}
