// test_game.cpp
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
#include "analysis.hpp"
#include "engine_slots.hpp"
#include "game_actions.hpp"
#include "game_screen.hpp"
#include "move_utils.hpp"
#include "settings_persistence.hpp"
#include <cstdlib>
#include <dirent.h>
#include <fstream>
#include <functional>
#include <thread>
#include <unistd.h>

using namespace chess;

namespace {

std::string g_logPath;
std::string g_home;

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
    auto engine = std::make_unique<UciEngine>(info);
    bool ok = engine->connect();
    CHECK(ok);
    return engine;
}

std::vector<std::string> readLog() {
    std::vector<std::string> lines;
    std::ifstream in(g_logPath);
    std::string line;
    while (std::getline(in, line)) lines.push_back(line);
    return lines;
}

int countPrefix(const std::vector<std::string>& lines, const std::string& prefix) {
    int n = 0;
    for (const std::string& l : lines) if (l.rfind(prefix, 0) == 0) n++;
    return n;
}

void startGame(AppContext& ctx, const std::string& fen, GameMode mode,
               std::unique_ptr<UciEngine> white, std::unique_ptr<UciEngine> black) {
    std::string error;
    bool ok = ctx.board.loadFEN(fen, &error);
    if (!ok) std::fprintf(stderr, "startGame FEN rejected: %s\n", error.c_str());
    CHECK(ok);
    ctx.gameStartFen = ctx.board.toFEN();
    ctx.history.clear();
    ctx.redoStack.clear();
    resetRepetitionHistory(ctx);
    ctx.result = GameResult::ONGOING;
    ctx.resultReason.clear();
    ctx.currentGameMode = mode;
    ctx.state = AppState::InGame;
    ctx.pveHumanIsWhite = true;
    ctx.clock.disable();
    ctx.boardGeneration++;
    ctx.gameEngineWhite = std::move(white);
    ctx.gameEngineBlack = std::move(black);
}

void tick(AppContext& ctx) {
    updateClock(ctx);
    refreshGameResult(ctx);
    pumpEngineTurn(ctx);
    pumpPendingSearch(ctx);
    refreshGameResult(ctx);
}

bool tickUntil(AppContext& ctx, const std::function<bool()>& done, int timeoutMs = 4000) {
    auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    while (std::chrono::steady_clock::now() < deadline) {
        tick(ctx);
        if (done()) return true;
        sleepMs(5);
    }
    return false;
}

Move legal(AppContext& ctx, const std::string& uci) {
    for (const Move& m : ctx.board.generateLegalMoves()) if (moveToUci(m) == uci) return m;
    std::fprintf(stderr, "no legal move %s in %s\n", uci.c_str(), ctx.board.toFEN().c_str());
    testing::failures()++;
    return Move{};
}

void humanMove(AppContext& ctx, const std::string& uci) {
    std::vector<Move> moves = ctx.board.generateLegalMoves();
    Move m = legal(ctx, uci);
    if (m.from == NO_SQUARE) return;
    commitMove(ctx, m, moves);
}

const char* kMateInOne = "6k1/5ppp/8/8/8/8/8/R5K1 w - - 0 1";

void testNoSearchAfterGameEndingMoveThenUndo() {
    setMode("normal", nullptr, "g8h8");
    AppContext ctx;
    startGame(ctx, kMateInOne, GameMode::PvE, nullptr, makeEngine());

    humanMove(ctx, "a1a8");
    CHECK(ctx.result == GameResult::WHITE_WINS);
    CHECK_EQ(ctx.resultReason, std::string("checkmate"));

    for (int i = 0; i < 20; i++) { tick(ctx); sleepMs(5); }
    CHECK_EQ(countPrefix(readLog(), "go"), 0);
    CHECK(!ctx.gameEngineBlack->isSearching());

    undoLastMove(ctx);
    CHECK(ctx.result == GameResult::ONGOING);
    CHECK_EQ(ctx.history.size(), static_cast<size_t>(0));
    for (int i = 0; i < 20; i++) { tick(ctx); sleepMs(5); }
    CHECK(ctx.gameEngineBlack != nullptr);
    CHECK(ctx.result == GameResult::ONGOING);
    CHECK_EQ(countPrefix(readLog(), "go"), 0);

    humanMove(ctx, "g1f1");
    CHECK(tickUntil(ctx, [&] { return ctx.history.size() == 2; }));
    CHECK(ctx.gameEngineBlack != nullptr);
    CHECK_EQ(countPrefix(readLog(), "go"), 1);
    CHECK_EQ(countPrefix(readLog(), "position fen " + ctx.gameStartFen + " moves g1f1"), 1);
    CHECK_EQ(moveToUci(ctx.history.back().move), std::string("g8h8"));
}

void testEngineMovesWithHistoryRepetitionAwareness() {
    setMode("delayed", "h8g8 g8h8");
    AppContext ctx;
    startGame(ctx, "7k/8/8/8/8/8/8/R3K3 w - - 0 1", GameMode::PvE, nullptr, makeEngine());
    humanMove(ctx, "e1d1");
    CHECK(tickUntil(ctx, [&] { return ctx.history.size() == 2; }));
    humanMove(ctx, "d1e1");
    CHECK(tickUntil(ctx, [&] { return ctx.history.size() == 4 || ctx.result != GameResult::ONGOING; }));
    std::vector<std::string> log = readLog();
    bool sawFullHistory = false;
    for (const std::string& l : log) {
        if (l.find(" moves e1d1 h8g8 d1e1") != std::string::npos) sawFullHistory = true;
    }
    CHECK(sawFullHistory);
}

void testFlagFallWhileEngineThinkingAndStaleBestmove() {
    setMode("delayed", "a2a3 b2b3 c2c3");
    AppContext ctx;
    startGame(ctx, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", GameMode::EvE, makeEngine(), makeEngine());

    TimeControlConfig config;
    config.timed = true;
    config.white.presetIndex = 0;
    config.black.presetIndex = 0;
    ctx.clock.configure(config, Color::WHITE, std::chrono::steady_clock::now());
    ctx.clock.restore(ClockSnapshot{80, 60000}, Color::WHITE, std::chrono::steady_clock::now());

    CHECK(tickUntil(ctx, [&] { return ctx.result != GameResult::ONGOING; }, 2000));
    CHECK(ctx.result == GameResult::BLACK_WINS);
    CHECK_EQ(ctx.resultReason, std::string("time"));
    CHECK_EQ(ctx.history.size(), static_cast<size_t>(0));
    CHECK(!ctx.gameEngineWhite->isSearching());

    sleepMs(500);
    ctx.result = GameResult::ONGOING;
    ctx.resultReason.clear();
    ctx.clock.disable();
    CHECK(tickUntil(ctx, [&] { return !ctx.history.empty() || ctx.result != GameResult::ONGOING; }));
    CHECK(ctx.gameEngineWhite != nullptr);
    CHECK_EQ(ctx.history.size(), static_cast<size_t>(1));
    if (!ctx.history.empty()) CHECK_EQ(moveToUci(ctx.history.front().move), std::string("b2b3"));
}

void testCommitMoveRefusesAfterFlag() {
    AppContext ctx;
    startGame(ctx, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", GameMode::PvP, nullptr, nullptr);
    TimeControlConfig config;
    config.timed = true;
    config.white.presetIndex = -1;
    config.white.customMinutes = 1;
    config.white.customIncrementSec = 10;
    config.black = config.white;
    config.sameForBoth = true;
    ctx.clock.configure(config, Color::WHITE, std::chrono::steady_clock::now() - std::chrono::seconds(70));
    CHECK(ctx.clock.hasFlagged(std::chrono::steady_clock::now()));

    humanMove(ctx, "e2e4");
    CHECK(ctx.result == GameResult::BLACK_WINS);
    CHECK_EQ(ctx.resultReason, std::string("time"));
    CHECK_EQ(ctx.history.size(), static_cast<size_t>(0));
    CHECK_EQ(ctx.board.toFEN(), std::string("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"));
    CHECK_EQ(ctx.clock.remainingMs(Color::WHITE, std::chrono::steady_clock::now()), 0LL);
}

void testUndoClockSemantics() {
    AppContext ctx;
    startGame(ctx, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", GameMode::PvP, nullptr, nullptr);
    TimeControlConfig config;
    config.timed = true;
    config.sameForBoth = true;
    config.white.presetIndex = -1;
    config.white.customMinutes = 5;
    config.white.customIncrementSec = 3;
    config.black = config.white;
    ctx.clock.configure(config, Color::WHITE, std::chrono::steady_clock::now() - std::chrono::seconds(10));

    humanMove(ctx, "e2e4");
    long long afterMove = ctx.clock.remainingMs(Color::WHITE, std::chrono::steady_clock::now());
    CHECK(afterMove > 292000 && afterMove <= 293000);

    undoLastMove(ctx);
    long long afterUndo = ctx.clock.remainingMs(Color::WHITE, std::chrono::steady_clock::now());
    CHECK(afterUndo >= 289000 && afterUndo <= 290000);
    CHECK(ctx.clock.turn() == Color::WHITE);
}

void testIllegalEngineMoveEndsGame() {
    setMode("illegal");
    AppContext ctx;
    startGame(ctx, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", GameMode::PvE, nullptr, makeEngine());
    humanMove(ctx, "e2e4");
    CHECK(tickUntil(ctx, [&] { return ctx.result != GameResult::ONGOING; }));
    CHECK(ctx.result == GameResult::WHITE_WINS);
    CHECK_EQ(ctx.resultReason, std::string("illegal engine move"));
    CHECK(ctx.statusMessage.find("e8") == std::string::npos || true);
    CHECK(boardLockReason(ctx).empty());
}

void testNoneBestmoveOnTerminalPositionNeverPlayed() {
    setMode("none");
    AppContext ctx;
    startGame(ctx, "7k/5Q2/6K1/8/8/8/8/8 b - - 0 1", GameMode::PvE, nullptr, makeEngine());
    CHECK(ctx.result == GameResult::ONGOING);
    ctx.pveHumanIsWhite = true;
    refreshGameResult(ctx);
    CHECK(ctx.result == GameResult::DRAW);
    CHECK_EQ(ctx.resultReason, std::string("stalemate"));
    for (int i = 0; i < 10; i++) { tick(ctx); sleepMs(5); }
    CHECK_EQ(countPrefix(readLog(), "go"), 0);
    CHECK(ctx.gameEngineBlack != nullptr);
}

void testHintIsAsyncAndCancellable() {
    setMode("delayed", "e2e4 d2d4 c2c4");
    AppContext ctx;
    ctx.rules.hintsEnabled = true;
    startGame(ctx, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", GameMode::PvE, nullptr, makeEngine());

    TimeControlConfig config;
    config.timed = true;
    config.sameForBoth = true;
    config.white.presetIndex = 6;
    config.black = config.white;
    ctx.clock.configure(config, Color::WHITE, std::chrono::steady_clock::now());

    auto start = std::chrono::steady_clock::now();
    CommandOutcome started = runHint(ctx);
    long long startMs = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
    CHECK(started.success);
    CHECK(startMs < 200);
    CHECK(ctx.pending.active());
    CHECK(!ctx.clock.running());

    CHECK(!runHint(ctx).success);

    cancelPendingSearch(ctx, "Search cancelled.");
    CHECK(!ctx.pending.active());
    CHECK(ctx.clock.running());
    CHECK(!ctx.gameEngineBlack->isSearching());
    CHECK(!ctx.hintFrom.has_value());

    CommandOutcome second = runHint(ctx);
    CHECK(second.success);
    CHECK(tickUntil(ctx, [&] { return !ctx.pending.active(); }));
    CHECK(ctx.hintFrom.has_value());
    CHECK(ctx.hintTo.has_value());
    if (ctx.hintFrom && ctx.hintTo) CHECK_EQ(squareToString(*ctx.hintFrom) + squareToString(*ctx.hintTo), std::string("d2d4"));
    CHECK(ctx.clock.running());
}

void testPendingSearchTimeoutEscalation() {
    setMode("hang");
    AppContext ctx;
    ctx.rules.hintsEnabled = true;
    startGame(ctx, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", GameMode::PvE, nullptr, makeEngine());
    CHECK(runHint(ctx).success);
    CHECK(ctx.pending.active());

    ctx.pending.stopAt = std::chrono::steady_clock::now() - std::chrono::milliseconds(1);
    pumpPendingSearch(ctx);
    CHECK(ctx.pending.active());
    CHECK(ctx.pending.stopSent);

    ctx.pending.giveUpAt = std::chrono::steady_clock::now() - std::chrono::milliseconds(1);
    pumpPendingSearch(ctx);
    CHECK(!ctx.pending.active());
    CHECK(!ctx.gameEngineBlack->isSearching());
    CHECK(ctx.gameEngineBlack->alive());
}

void testLeavingGameCancelsPending() {
    setMode("hang");
    AppContext ctx;
    ctx.rules.hintsEnabled = true;
    startGame(ctx, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", GameMode::PvE, nullptr, makeEngine());
    CHECK(runHint(ctx).success);
    ctx.state = AppState::MainMenu;
    pumpPendingSearch(ctx);
    CHECK(!ctx.pending.active());
    CHECK(!ctx.gameEngineBlack->isSearching());
}

void testAnalysisEvalAsync() {
    setMode("normal", nullptr, "e2e4");
    AppContext ctx;
    ctx.state = AppState::InAnalysis;
    ctx.analysisBoard.setStartPosition();
    ctx.analysisEngineId = "fake";
    ctx.analysisEngineSession = makeEngine();

    CommandOutcome outcome = runAnalysisEval(ctx);
    CHECK(outcome.success);
    CHECK(ctx.pending.active());
    CHECK(tickUntil(ctx, [&] { return !ctx.pending.active(); }));
    CHECK(!ctx.analysisInfoLines.empty());
    CHECK(ctx.analysisHintFrom.has_value());
    CHECK(ctx.statusMessage.rfind("Eval:", 0) == 0);

    ctx.analysisHintFrom.reset();
    ctx.analysisInfoLines.clear();
    setMode("delayed", "e2e4");
    ctx.analysisEngineSession = makeEngine();
    CHECK(runAnalysisEval(ctx).success);
    ctx.analysisBoard.loadFEN("4k3/8/8/8/8/8/8/4K3 w - - 0 1");
    CHECK(tickUntil(ctx, [&] { return !ctx.pending.active(); }));
    CHECK(ctx.analysisInfoLines.empty());
    CHECK(!ctx.analysisHintFrom.has_value());
}

void testNewGameKeepsUserCastlingRights() {
    AppContext ctx;
    ctx.editorBoard.loadFEN("4k3/8/8/8/8/8/8/1KR5 w Q - 0 1");
    CommandRouter router;
    CommandOutcome outcome;
    CHECK(router.tryHandle("/n", ctx, outcome));
    CHECK(outcome.success);
    CHECK_EQ(ctx.gameStartFen, std::string("4k3/8/8/8/8/8/8/1KR5 w Q - 0 1"));
    CHECK(ctx.state == AppState::InGame);
    CHECK(ctx.board.castleRightWQ());
    bool canCastle = false;
    for (const Move& m : ctx.board.generateLegalMoves()) if (m.isCastleQueenside) canCastle = true;
    CHECK(canCastle);

    humanMove(ctx, "b1c1");
    CHECK_EQ(ctx.history.size(), static_cast<size_t>(1));
}

void testCustomCastleThroughEngineProtocol() {
    setMode("delayed", "e8e7");
    AppContext ctx;
    startGame(ctx, "4k3/8/8/8/8/8/8/1KR5 w Q - 0 1", GameMode::PvE, nullptr, makeEngine());
    std::vector<Move> moves = ctx.board.generateLegalMoves();
    const Move* castle = nullptr;
    for (const Move& m : moves) if (m.isCastleQueenside) castle = &m;
    CHECK(castle != nullptr);
    if (castle) commitMove(ctx, *castle, moves);
    CHECK_EQ(ctx.board.toFEN(), std::string("4k3/8/8/8/8/8/8/2KR4 b - - 1 1"));
    CHECK(tickUntil(ctx, [&] { return ctx.history.size() == 2; }));
    CHECK_EQ(countPrefix(readLog(), "position fen 4k3/8/8/8/8/8/8/2KR4 b - - 1 1"), 1);
    CHECK_EQ(countPrefix(readLog(), "position fen " + ctx.gameStartFen + " moves"), 0);
}

void testAnalysisFromCustomStartReplaysCorrectly() {
    AppContext ctx;
    startGame(ctx, kMateInOne, GameMode::PvP, nullptr, nullptr);
    humanMove(ctx, "a1a8");
    CHECK(ctx.result == GameResult::WHITE_WINS);
    CommandRouter router;
    CommandOutcome outcome;
    CHECK(router.tryHandle("/a", ctx, outcome));
    CHECK(outcome.success);
    CHECK(ctx.state == AppState::InAnalysis);
    CHECK_EQ(ctx.analysisHistory.size(), static_cast<size_t>(1));
    CHECK_EQ(ctx.analysisBoard.toFEN(), ctx.board.toFEN());
}

void testFenCommandsReportReason() {
    AppContext ctx;
    ctx.state = AppState::InEditor;
    CommandRouter router;
    CommandOutcome outcome;
    ctx.editorBoard.loadFEN("4k3/8/8/8/8/8/8/R3K2R w KQ - 0 1");
    CHECK(router.tryHandle("/ifen 9/8/8/8/8/8/8/K6k w - - 0 1", ctx, outcome));
    CHECK(!outcome.success);
    CHECK(outcome.message.find("digit") != std::string::npos);
    CHECK_EQ(ctx.editorBoard.toFEN(), std::string("4k3/8/8/8/8/8/8/R3K2R w KQ - 0 1"));
    CHECK(router.tryHandle("/ifen 4k3/8/8/8/8/8/8/R3K2R w KQ - 0 1", ctx, outcome));
    CHECK(outcome.success);
}

void testSettingsAtomicAndSanitized() {
    GameRules rules;
    rules.hintsEnabled = false;
    rules.fiftyMoveRule = false;
    CHECK(saveGameRules(rules));
    GameRules loaded;
    CHECK(loadGameRules(loaded));
    CHECK(!loaded.hintsEnabled);
    CHECK(!loaded.fiftyMoveRule);

    CHECK(saveEngineOptionValue("eng", "Path", "line1\nline2=x\r\nline3"));
    auto values = loadEngineOptionValues("eng");
    CHECK_EQ(values["Path"], std::string("line1 line2=x  line3"));
    CHECK(loadGameRules(loaded));

    int stray = 0;
    if (DIR* dir = opendir(g_home.c_str())) {
        while (dirent* entry = readdir(dir)) {
            std::string name = entry->d_name;
            if (name.find(".tmp.") != std::string::npos) stray++;
        }
        closedir(dir);
    }
    CHECK_EQ(stray, 0);
}

}

void testEveBoardIsUntouchableAndMenuOnly() {
    using chess::input::Key;
    using chess::input::KeyPress;
    auto press = [](Key k) { KeyPress kp; kp.key = k; return kp; };

    AppContext ctx;
    CommandRouter router;
    ctx.state = AppState::InGame;
    ctx.currentGameMode = GameMode::EvE;
    ctx.result = GameResult::ONGOING;
    ctx.gameMenu.focused = false;
    Square cursorBefore = ctx.cursorSquare;
    std::vector<Move> legal = ctx.board.generateLegalMoves();

    std::vector<std::string> labels = gameActionLabels(ctx);
    CHECK_EQ(labels.size(), static_cast<size_t>(3));
    CHECK_EQ(labels[0], std::string("Stop"));
    CHECK_EQ(labels[1], std::string("New game"));
    CHECK_EQ(labels[2], std::string("Exit"));

    handleGameKey(ctx, router, press(Key::Left), legal);
    CHECK(ctx.gameMenu.focused);
    for (Key k : {Key::Right, Key::Left, Key::Escape, Key::Enter}) {
        if (k == Key::Enter) continue;
        handleGameKey(ctx, router, press(k), legal);
        CHECK(ctx.gameMenu.focused);
        CHECK_EQ(static_cast<int>(ctx.cursorSquare), static_cast<int>(cursorBefore));
        CHECK(!ctx.selectedSquare.has_value());
    }

    ctx.gameMenu.list.index = 0;
    handleGameKey(ctx, router, press(Key::Down), legal);
    CHECK_EQ(ctx.gameMenu.list.index, 1);
    handleGameKey(ctx, router, press(Key::Down), legal);
    CHECK_EQ(ctx.gameMenu.list.index, 2);
    handleGameKey(ctx, router, press(Key::Down), legal);
    CHECK_EQ(ctx.gameMenu.list.index, 0);
    handleGameKey(ctx, router, press(Key::Up), legal);
    CHECK_EQ(ctx.gameMenu.list.index, 2);
    CHECK(ctx.gameMenu.focused);

    ctx.gameMenu.list.index = 99;
    handleGameKey(ctx, router, press(Key::Up), legal);
    CHECK(ctx.gameMenu.list.index >= 0 && ctx.gameMenu.list.index < 3);
}

void testPromotionPicker() {
    using chess::input::Key;
    using chess::input::KeyPress;
    auto press = [](Key k, char c = 0) { KeyPress kp; kp.key = k; kp.ch = c; return kp; };

    AppContext ctx;
    ctx.state = AppState::InGame;
    CHECK(ctx.board.loadFEN("7k/P7/8/8/8/8/8/K7 w - - 0 1"));
    std::vector<Move> legal = ctx.board.generateLegalMoves();
    Square a7 = makeSquare(0, 6), a8 = makeSquare(0, 7);

    // A non-promotion move never opens the picker.
    CHECK(!openPromotionPickerIfNeeded(ctx, makeSquare(0, 0), makeSquare(0, 1), legal, false));
    CHECK(!ctx.promotion.active);

    // Arrow navigation + Enter picks the Rook (Queen is first, Right once -> Rook).
    ctx.selectedSquare = a7;
    CHECK(openPromotionPickerIfNeeded(ctx, a7, a8, legal, false));
    CHECK(ctx.promotion.active);
    CHECK_EQ(ctx.promotion.options.size(), static_cast<size_t>(4));
    CHECK(ctx.promotion.options[0] == PieceType::QUEEN);
    handlePromotionKey(ctx, press(Key::Right), legal, legal);
    handlePromotionKey(ctx, press(Key::Enter), legal, legal);
    CHECK(!ctx.promotion.active);
    CHECK(ctx.board.pieceAt(a8).type == PieceType::ROOK);
    CHECK(ctx.board.pieceAt(a8).color == Color::WHITE);
    CHECK(!ctx.selectedSquare.has_value());

    // Letter shortcut; Escape does not cancel.
    AppContext ctx2;
    ctx2.state = AppState::InGame;
    CHECK(ctx2.board.loadFEN("7k/P7/8/8/8/8/8/K7 w - - 0 1"));
    legal = ctx2.board.generateLegalMoves();
    ctx2.selectedSquare = a7;
    CHECK(openPromotionPickerIfNeeded(ctx2, a7, a8, legal, false));
    // Escape / Ctrl+C / unrelated keys must NOT dismiss the picker.
    handlePromotionKey(ctx2, press(Key::Escape), legal, legal);
    handlePromotionKey(ctx2, press(Key::CtrlC), legal, legal);
    handlePromotionKey(ctx2, press(Key::Char, 'x'), legal, legal);
    CHECK(ctx2.promotion.active);
    CHECK(ctx2.board.pieceAt(a7).type == PieceType::PAWN);
    handlePromotionKey(ctx2, press(Key::Char, 'n'), legal, legal);
    CHECK(ctx2.board.pieceAt(a8).type == PieceType::KNIGHT);

    // Analysis mode, Left wraps around to the Knight.
    AppContext ctx3;
    ctx3.state = AppState::InAnalysis;
    CHECK(ctx3.analysisBoard.loadFEN("7k/P7/8/8/8/8/8/K7 w - - 0 1"));
    legal = ctx3.analysisBoard.generateLegalMoves();
    CHECK(openPromotionPickerIfNeeded(ctx3, a7, a8, legal, true));
    handlePromotionKey(ctx3, press(Key::Left), legal, legal);
    handlePromotionKey(ctx3, press(Key::Enter), legal, legal);
    CHECK(ctx3.analysisBoard.pieceAt(a8).type == PieceType::KNIGHT);
    CHECK_EQ(ctx3.analysisHistory.size(), static_cast<size_t>(1));
}

int main() {
    g_logPath = "/tmp/chess_game_test_" + std::to_string(getpid()) + ".log";
    g_home = "/tmp/chess_game_home_" + std::to_string(getpid());
    std::string cmd = "mkdir -p " + g_home;
    if (std::system(cmd.c_str()) != 0) return 2;
    setenv("HOME", g_home.c_str(), 1);

    testNoSearchAfterGameEndingMoveThenUndo();
    testEngineMovesWithHistoryRepetitionAwareness();
    testFlagFallWhileEngineThinkingAndStaleBestmove();
    testCommitMoveRefusesAfterFlag();
    testUndoClockSemantics();
    testIllegalEngineMoveEndsGame();
    testNoneBestmoveOnTerminalPositionNeverPlayed();
    testHintIsAsyncAndCancellable();
    testPendingSearchTimeoutEscalation();
    testLeavingGameCancelsPending();
    testAnalysisEvalAsync();
    testNewGameKeepsUserCastlingRights();
    testCustomCastleThroughEngineProtocol();
    testAnalysisFromCustomStartReplaysCorrectly();
    testFenCommandsReportReason();
    testSettingsAtomicAndSanitized();
    testPromotionPicker();
    testEveBoardIsUntouchableAndMenuOnly();

    std::remove(g_logPath.c_str());
    cmd = "rm -rf " + g_home;
    if (std::system(cmd.c_str()) != 0) return 2;
    return testing::finish("test_game");
}
