// test_puzzle.cpp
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
#include "bb_position.hpp"
#include "bb_search.hpp"
#include "durable_file.hpp"
#include "glicko2.hpp"
#include "move_utils.hpp"
#include "puzzle_app.hpp"
#include "puzzle_bank.hpp"
#include "puzzle_difficulty.hpp"
#include "puzzle_generator.hpp"
#include "puzzle_profile.hpp"
#include "puzzle_session.hpp"
#include "puzzle_showcase.hpp"
#include "puzzle_themes.hpp"
#include "puzzle_worker.hpp"
#include <chrono>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <unistd.h>

using namespace chess;
using namespace chess::puzzle;

namespace {

Puzzle makePuzzle(const std::string& fen, std::vector<std::string> moves, double rating = 1200.0, uint64_t themes = 0) {
    Puzzle p;
    p.fen = fen;
    p.moves = std::move(moves);
    p.id = makePuzzleId(p.fen, p.moves);
    p.rating.rating = rating;
    p.rating.deviation = 120.0;
    p.rating.volatility = 0.06;
    p.themes = themes;
    return p;
}

const char* BACK_RANK_FEN = "6k1/5ppp/8/8/8/8/5PPP/3R2K1 b - - 0 1";

Puzzle backRankPuzzle() { return makePuzzle(BACK_RANK_FEN, {"g8h8", "d1d8"}, 600.0); }

Puzzle twoMovePuzzle() {
    return makePuzzle("r4rk1/5ppp/8/8/8/8/5PPP/R4RK1 b - - 0 1", {"a8a7", "a1a7", "f8e8", "a7a8"}, 900.0);
}

Move findMove(PuzzleSession& s, const std::string& uci) {
    for (const Move& m : s.legalMoves()) if (moveToUci(m) == uci) return m;
    return Move{};
}

std::string tempPath(const char* name) {
    return std::string("/tmp/chess_test_") + name + "_" + std::to_string(static_cast<long>(getpid())) + ".txt";
}

void testGlicko2PaperExample() {
    glicko2::Rating player;
    player.rating = 1500.0;
    player.deviation = 200.0;
    player.volatility = 0.06;
    std::vector<glicko2::Outcome> outcomes = {
        {{1400.0, 30.0, 0.06}, 1.0},
        {{1550.0, 100.0, 0.06}, 0.0},
        {{1700.0, 300.0, 0.06}, 0.0},
    };
    glicko2::Rating r = glicko2::update(player, outcomes, 0.5);
    CHECK(std::abs(r.rating - 1464.06) < 0.05);
    CHECK(std::abs(r.deviation - 151.52) < 0.05);
    CHECK(std::abs(r.volatility - 0.05999) < 0.0001);
}

void testGlicko2Behaviour() {
    glicko2::Rating fresh;
    glicko2::Rating puzzleRating{1500.0, 100.0, 0.06};
    glicko2::Rating won = glicko2::update(fresh, {{puzzleRating, 1.0}});
    glicko2::Rating lost = glicko2::update(fresh, {{puzzleRating, 0.0}});
    CHECK(won.rating > fresh.rating);
    CHECK(lost.rating < fresh.rating);
    CHECK(won.deviation < fresh.deviation);
    CHECK(won.provisional());
    CHECK(glicko2::expectedScore({1700, 80, 0.06}, {1500, 80, 0.06}) > 0.5);
    CHECK(glicko2::expectedScore({1300, 80, 0.06}, {1500, 80, 0.06}) < 0.5);
    glicko2::Rating idle = glicko2::update(fresh, {});
    CHECK(idle.deviation <= glicko2::MAX_DEVIATION);
    glicko2::Rating settled{1500.0, 60.0, 0.06};
    CHECK(glicko2::grow(settled, 10.0).deviation > settled.deviation);
}

void testThemeStrings() {
    uint64_t mask = themeBit(Theme::Fork) | themeBit(Theme::MateIn2) | themeBit(Theme::Endgame);
    CHECK_EQ(themesFromString(themesToString(mask)), mask);
    Theme t;
    CHECK(themeFromId("backRankMate", t));
    CHECK(t == Theme::BackRankMate);
    CHECK(!themeFromId("nonsense", t));
    for (int i = 0; i < THEME_COUNT; i++) {
        Theme th;
        CHECK(themeFromId(themeId(static_cast<Theme>(i)), th));
        CHECK(!themeLabel(static_cast<Theme>(i)).empty());
    }
}

uint64_t themesOf(const char* fen, std::vector<std::string> moves) {
    ThemeContext ctx;
    ctx.finalScoreCp = 900;
    return detectThemes(fen, moves, ctx);
}

void testThemeDetection() {
    uint64_t t = themesOf(BACK_RANK_FEN, {"g8h8", "d1d8"});
    CHECK(hasTheme(t, Theme::Mate));
    CHECK(hasTheme(t, Theme::MateIn1));
    CHECK(hasTheme(t, Theme::BackRankMate));
    CHECK(hasTheme(t, Theme::OneMove));

    t = themesOf("6rk/p5pp/8/6N1/8/8/8/6K1 b - - 0 1", {"a7a6", "g5f7"});
    CHECK(hasTheme(t, Theme::SmotheredMate));
    CHECK(hasTheme(t, Theme::MateIn1));

    t = themesOf("r3k3/8/8/3N4/8/8/8/4K3 b - - 0 1", {"a8a6", "d5c7"});
    CHECK(hasTheme(t, Theme::Fork));
    CHECK(!hasTheme(t, Theme::Mate));

    t = themesOf("4k3/3p4/8/4P3/8/8/8/4K3 b - - 0 1", {"d7d5", "e5d6"});
    CHECK(hasTheme(t, Theme::EnPassant));
    CHECK(hasTheme(t, Theme::PawnEndgame));
    CHECK(hasTheme(t, Theme::Endgame));

    t = themesOf("8/4P1k1/8/8/8/8/8/K7 b - - 0 1", {"g7g6", "e7e8n"});
    CHECK(hasTheme(t, Theme::Promotion));
    CHECK(hasTheme(t, Theme::UnderPromotion));

    t = themesOf("rnbqkbnr/pppp1ppp/8/4p3/8/5P2/PPPPP1PP/RNBQKBNR w KQkq - 0 2", {"g2g4", "d8h4"});
    CHECK(hasTheme(t, Theme::Opening));
    CHECK(hasTheme(t, Theme::MateIn1));

    CHECK_EQ(themesOf(BACK_RANK_FEN, {"g8h8", "a1a2"}), static_cast<uint64_t>(0));
    CHECK_EQ(themesOf("garbage", {"e2e4", "e7e5"}), static_cast<uint64_t>(0));
}

void testDifficultyEstimate() {
    DifficultyFeatures easy;
    easy.solveDepth = 1;
    easy.solverMoves = 1;
    easy.mate = true;
    easy.firstCheck = true;
    easy.firstCapture = true;
    easy.gapCp = 1000;
    DifficultyFeatures hard;
    hard.solveDepth = 8;
    hard.solverMoves = 5;
    hard.quiet = true;
    hard.gapCp = 150;
    hard.themes = themeBit(Theme::Sacrifice) | themeBit(Theme::Deflection);
    int e = estimateRating(easy), h = estimateRating(hard);
    CHECK(e >= MIN_PUZZLE_RATING);
    CHECK(h > e + 800);
    CHECK(h <= 2800);
    DifficultyFeatures deeper = hard;
    deeper.solveDepth = 10;
    CHECK(estimateRating(deeper) >= h);
}

void testPuzzleSerialization() {
    Puzzle p = twoMovePuzzle();
    p.themes = themeBit(Theme::Mate) | themeBit(Theme::Short);
    p.plays = 7;
    p.rating.rating = 1337.0;
    std::string line = serializePuzzle(p);
    Puzzle q;
    CHECK(parsePuzzleLine(line, q));
    CHECK_EQ(q.id, p.id);
    CHECK_EQ(q.fen, p.fen);
    CHECK(q.moves == p.moves);
    CHECK_EQ(q.themes, p.themes);
    CHECK_EQ(q.plays, 7);
    CHECK_EQ(static_cast<int>(q.rating.rating), 1337);

    Puzzle bad;
    CHECK(!parsePuzzleLine("x|y|z", bad));
    CHECK(!parsePuzzleLine("id|" + std::string(BACK_RANK_FEN) + "|g8h8 a1a2|mate|900", bad));
    CHECK(!parsePuzzleLine("id|" + std::string(BACK_RANK_FEN) + "|g8h8|mate|900", bad));
}

void testBank() {
    PuzzleBank bank;
    std::mt19937_64 rng(1);
    Puzzle a = backRankPuzzle();
    a.themes = themeBit(Theme::Mate);
    Puzzle b = twoMovePuzzle();
    b.themes = themeBit(Theme::Short);
    b.rating.rating = 1800.0;
    CHECK(bank.add(a, true));
    CHECK(!bank.add(a, true));
    CHECK(bank.add(b, true));
    CHECK_EQ(static_cast<int>(bank.size()), 2);
    CHECK(bank.contains(a.id));
    CHECK(bank.find(b.id) != nullptr);

    PuzzleQuery q;
    q.targetRating = 650.0;
    q.window = 100;
    const Puzzle* picked = bank.pick(q, rng);
    CHECK(picked && picked->id == a.id);
    q.targetRating = 1800.0;
    picked = bank.pick(q, rng);
    CHECK(picked && picked->id == b.id);

    q.requiredThemes = themeBit(Theme::Mate);
    picked = bank.pick(q, rng);
    CHECK(picked && picked->id == a.id);
    q.requiredThemes = themeBit(Theme::Fork);
    CHECK(bank.pick(q, rng) == nullptr);

    q.requiredThemes = 0;
    std::vector<std::string> exclude = {a.id};
    q.exclude = &exclude;
    q.targetRating = 650.0;
    picked = bank.pick(q, rng);
    CHECK(picked != nullptr);

    CHECK_EQ(bucketOf(400.0), 0);
    CHECK_EQ(bucketOf(2999.0), BUCKET_COUNT - 1);
    CHECK_EQ(bank.countNear(600.0, 50), 1);
    CHECK((bank.wantedBuckets() & 1ULL) != 0);

    PuzzleBank capped;
    int added = 0;
    for (int i = 0; i < BUCKET_CAP + 20; i++) {
        Puzzle c = backRankPuzzle();
        c.id = "id" + std::to_string(i);
        if (capped.add(c, true)) added++;
    }
    CHECK_EQ(added, BUCKET_CAP);
}

void testBankPersistence() {
    std::string path = tempPath("bank");
    PuzzleBank bank;
    Puzzle a = backRankPuzzle();
    a.plays = 3;
    bank.add(a, false);
    bank.add(twoMovePuzzle(), false);
    CHECK(bank.saveFile(path));

    PuzzleBank loaded;
    CHECK(loaded.loadFile(path, false));
    CHECK_EQ(static_cast<int>(loaded.size()), 2);
    CHECK_EQ(loaded.find(a.id)->plays, 3);

    PuzzleBank seeded;
    seeded.add(backRankPuzzle(), false);
    CHECK(seeded.loadFile(path, true));
    CHECK_EQ(static_cast<int>(seeded.size()), 2);
    CHECK_EQ(seeded.find(a.id)->plays, 3);
    CHECK(!loaded.loadFile("/nonexistent/dir/file.txt", false));
    std::remove(path.c_str());
}

void testProfileAttempts() {
    PuzzleProfile profile;
    Puzzle puzzle = makePuzzle(BACK_RANK_FEN, {"g8h8", "d1d8"}, 1500.0, themeBit(Theme::Mate) | themeBit(Theme::BackRankMate));
    puzzle.rating.deviation = 100.0;
    AttemptResult win = applyAttempt(profile, puzzle, true, 12);
    CHECK(win.success);
    CHECK(win.playerAfter > win.playerBefore);
    CHECK(win.puzzleAfter < win.puzzleBefore);
    CHECK_EQ(profile.solved, 1);
    CHECK_EQ(profile.streak, 1);
    CHECK_EQ(puzzle.plays, 1);
    CHECK_EQ(profile.themeSolved[static_cast<int>(Theme::Mate)], 1);
    CHECK(profile.rating.deviation < 500.0);

    Puzzle second = puzzle;
    second.id = "second";
    AttemptResult loss = applyAttempt(profile, second, false, 30);
    CHECK(loss.playerAfter < loss.playerBefore);
    CHECK(loss.puzzleAfter > loss.puzzleBefore);
    CHECK_EQ(profile.failed, 1);
    CHECK_EQ(profile.streak, 0);
    CHECK_EQ(profile.bestStreak, 1);
    CHECK_EQ(static_cast<int>(profile.history.size()), 2);
    CHECK_EQ(profile.themeTotal[static_cast<int>(Theme::BackRankMate)], 2);
    CHECK_EQ(static_cast<int>(profile.totalSeconds), 42);

    for (int i = 0; i < 200; i++) {
        Puzzle fresh = puzzle;
        fresh.id = "fresh" + std::to_string(i);
        applyAttempt(profile, fresh, i % 2 == 0, 5);
        puzzle.rating = fresh.rating;
    }
    CHECK(profile.history.size() <= HISTORY_CAP);
    CHECK(profile.rating.deviation < 200.0);
    CHECK(profile.rating.rating >= MIN_PUZZLE_RATING && profile.rating.rating <= MAX_PUZZLE_RATING);
    CHECK(puzzle.rating.rating >= MIN_PUZZLE_RATING && puzzle.rating.rating <= MAX_PUZZLE_RATING);
}

void testProfileConvergence() {
    PuzzleProfile profile;
    std::mt19937_64 rng(11);
    std::uniform_real_distribution<double> uni(0.0, 1.0);
    const double trueSkill = 1900.0;
    for (int i = 0; i < 400; i++) {
        Puzzle p = makePuzzle(BACK_RANK_FEN, {"g8h8", "d1d8"}, profile.targetRating());
        p.id = "conv" + std::to_string(i);
        p.rating.deviation = 80.0;
        glicko2::Rating hidden{trueSkill, 50.0, 0.06};
        double chance = glicko2::expectedScore(hidden, glicko2::Rating{p.rating.rating, 80.0, 0.06});
        applyAttempt(profile, p, uni(rng) < chance, 20);
    }
    CHECK(std::abs(profile.rating.rating - trueSkill) < 250.0);
    CHECK(profile.rating.deviation < 120.0);
}

void testProfilePersistence() {
    std::string path = tempPath("profile");
    PuzzleProfile p;
    Puzzle puzzle = makePuzzle(BACK_RANK_FEN, {"g8h8", "d1d8"}, 1500.0, themeBit(Theme::Fork));
    applyAttempt(p, puzzle, true, 9);
    Puzzle other = puzzle;
    other.id = "other1";
    applyAttempt(p, other, false, 4);
    p.difficulty = DifficultyMode::Harder;
    p.themeFilter = static_cast<int>(Theme::Pin);
    p.backgroundGeneration = false;
    rememberPuzzle(p, "abc123");
    CHECK(saveProfile(p, path));

    PuzzleProfile q;
    CHECK(loadProfile(q, path));
    CHECK_EQ(q.solved, p.solved);
    CHECK_EQ(q.failed, p.failed);
    CHECK_EQ(q.shownRating(), p.shownRating());
    CHECK(std::abs(q.rating.deviation - p.rating.deviation) < 0.01);
    CHECK(q.difficulty == DifficultyMode::Harder);
    CHECK_EQ(q.themeFilter, static_cast<int>(Theme::Pin));
    CHECK(!q.backgroundGeneration);
    CHECK(q.history == p.history);
    CHECK(q.recent == p.recent);
    CHECK(q.attempted == p.attempted);
    CHECK(q.priorOf(puzzle.id) == PriorResult::Solved);
    CHECK(q.priorOf("other1") == PriorResult::Failed);
    CHECK(q.priorOf("never") == PriorResult::None);
    CHECK_EQ(q.themeTotal[static_cast<int>(Theme::Fork)], 2);
    CHECK(!loadProfile(q, "/nonexistent/path.txt"));
    std::remove(path.c_str());

    p.reset();
    CHECK_EQ(p.attempts(), 0);
    CHECK_EQ(p.shownRating(), 1500);
    CHECK(p.attempted.empty());
    CHECK(p.difficulty == DifficultyMode::Harder);
    CHECK(p.targetRating() > 1500.0);
}

void testSessionSolve() {
    using Clock = PuzzleSession::Clock;
    PuzzleSession s;
    Clock::time_point t0 = Clock::now();
    CHECK(s.start(twoMovePuzzle(), t0));
    CHECK(s.phase() == PuzzlePhase::Starting);
    CHECK(s.waiting());
    CHECK(!s.tick(t0));
    CHECK(s.tick(t0 + std::chrono::milliseconds(PuzzleSession::FIRST_MOVE_DELAY_MS + 5)));
    CHECK(s.phase() == PuzzlePhase::Solving);
    CHECK(s.solverToMove());
    CHECK(s.solver() == Color::WHITE);
    CHECK_EQ(s.solverMovesTotal(), 2);
    CHECK_EQ(static_cast<int>(s.lastFrom()), static_cast<int>(squareFromString("a8")));

    Move first = findMove(s, "a1a7");
    CHECK(first.from != NO_SQUARE);
    CHECK(s.submit(first, t0) == SubmitResult::Correct);
    CHECK(s.waiting());
    CHECK(!s.solverToMove());
    CHECK(s.submit(first, t0) == SubmitResult::Rejected);
    s.flush();
    CHECK(s.solverToMove());
    Move second = findMove(s, "a7a8");
    CHECK(s.submit(second, t0) == SubmitResult::Solved);
    CHECK(s.phase() == PuzzlePhase::Solved);
    auto outcome = s.takeOutcome();
    CHECK(outcome.has_value() && *outcome);
    CHECK(!s.takeOutcome().has_value());
}

void testSessionWrongHintReveal() {
    using Clock = PuzzleSession::Clock;
    Clock::time_point t0 = Clock::now();

    PuzzleSession wrong;
    wrong.start(twoMovePuzzle(), t0);
    wrong.flush();
    Move bad = findMove(wrong, "a1a2");
    CHECK(wrong.submit(bad, t0) == SubmitResult::Wrong);
    CHECK(wrong.failed());
    auto outcome = wrong.takeOutcome();
    CHECK(outcome.has_value() && !*outcome);
    CHECK(wrong.solverToMove());
    CHECK_EQ(static_cast<int>(wrong.board().sideToMove() == Color::WHITE), 1);

    PuzzleSession hinted;
    hinted.start(backRankPuzzle(), t0);
    hinted.flush();
    CHECK(hinted.hint());
    CHECK_EQ(static_cast<int>(*hinted.hintFrom()), static_cast<int>(squareFromString("d1")));
    CHECK(!hinted.hintTo().has_value());
    CHECK(hinted.hint());
    CHECK_EQ(static_cast<int>(*hinted.hintTo()), static_cast<int>(squareFromString("d8")));
    CHECK(hinted.assisted());
    CHECK(hinted.submit(findMove(hinted, "d1d8"), t0) == SubmitResult::Solved);
    outcome = hinted.takeOutcome();
    CHECK(outcome.has_value() && !*outcome);

    PuzzleSession revealed;
    revealed.start(twoMovePuzzle(), t0);
    revealed.flush();
    revealed.reveal(t0);
    CHECK(revealed.waiting());
    revealed.flush();
    CHECK(revealed.phase() == PuzzlePhase::Revealed);
    CHECK(revealed.finished());
    outcome = revealed.takeOutcome();
    CHECK(outcome.has_value() && !*outcome);

    PuzzleSession skipped;
    skipped.start(backRankPuzzle(), t0);
    skipped.flush();
    skipped.forfeit();
    outcome = skipped.takeOutcome();
    CHECK(outcome.has_value() && !*outcome);

    PuzzleSession invalid;
    Puzzle broken = backRankPuzzle();
    broken.fen = "not a fen";
    CHECK(!invalid.start(broken, t0));
    CHECK(!invalid.active());
}

void testSessionAcceptsAnyMate() {
    using Clock = PuzzleSession::Clock;
    Puzzle p = makePuzzle("6k1/5ppp/8/8/8/8/5PPP/3R2K1 b - - 0 1", {"g8h8", "d1d8"}, 700.0);
    PuzzleSession s;
    s.start(p, Clock::now());
    s.flush();
    CHECK(s.submit(findMove(s, "d1d8"), Clock::now()) == SubmitResult::Solved);

    Puzzle q = makePuzzle("6k1/5ppp/8/8/8/8/5PPP/R2R2K1 b - - 0 1", {"g8h8", "d1d8"}, 700.0);
    PuzzleSession s2;
    CHECK(s2.start(q, Clock::now()));
    s2.flush();
    CHECK(s2.submit(findMove(s2, "a1a8"), Clock::now()) == SubmitResult::Solved);
    auto outcome = s2.takeOutcome();
    CHECK(outcome.has_value() && *outcome);

    Puzzle r = makePuzzle("6k1/5ppp/8/8/8/8/5PPP/R2R2K1 b - - 0 1", {"g8h8", "d1d8"}, 700.0);
    PuzzleSession s3;
    CHECK(s3.start(r, Clock::now()));
    s3.flush();
    CHECK(s3.submit(findMove(s3, "a1a2"), Clock::now()) == SubmitResult::Wrong);
}

void testGeneratorBuildsKnownTactic() {
    PuzzleGenerator generator(3);
    auto puzzle = generator.build("rnbqkbnr/pppp1ppp/8/4p3/8/5P2/PPPPP1PP/RNBQKBNR w KQkq - 0 2", "g2g4");
    CHECK(puzzle.has_value());
    if (puzzle) {
        CHECK(puzzle->valid());
        CHECK_EQ(static_cast<int>(puzzle->moves.size()), 2);
        CHECK_EQ(puzzle->moves[1], std::string("d8h4"));
        CHECK(hasTheme(puzzle->themes, Theme::MateIn1));
        CHECK(puzzle->rating.rating >= MIN_PUZZLE_RATING && puzzle->rating.rating <= 800.0);
    }
    auto none = generator.build("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", "e2e4");
    CHECK(!none.has_value());
    auto illegal = generator.build("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", "e2e5");
    CHECK(!illegal.has_value());
}

void checkPuzzleIsSound(const Puzzle& p) {
    CHECK(p.valid());
    CHECK_EQ(p.id, makePuzzleId(p.fen, p.moves));
    bb::Position pos;
    CHECK(pos.setFen(p.fen));
    bool legal = true;
    for (const std::string& uci : p.moves) {
        bb::Mv m = pos.parseUci(uci);
        if (m.isNull()) { legal = false; break; }
        pos.makeMove(m);
    }
    CHECK(legal);
    CHECK(p.rating.rating >= MIN_PUZZLE_RATING && p.rating.rating <= 2800.0);
    CHECK(p.themes != 0);
    if (hasTheme(p.themes, Theme::Mate)) CHECK(pos.isCheckmate());
    CHECK(hasTheme(p.themes, Theme::OneMove) || hasTheme(p.themes, Theme::Short) || hasTheme(p.themes, Theme::Long)
          || hasTheme(p.themes, Theme::VeryLong));
}

void testGeneratorSelfPlay() {
    PuzzleGenerator generator(2026);
    std::vector<std::string> seen;
    generator.setKnownCheck([&seen](const std::string& id) {
        for (const auto& s : seen) if (s == id) return true;
        return false;
    });
    for (int i = 0; i < 3; i++) {
        auto p = generator.next(nullptr);
        CHECK(p.has_value());
        if (!p) break;
        checkPuzzleIsSound(*p);
        seen.push_back(p->id);
    }
    CHECK(generator.stats().games >= 1);
    CHECK(generator.stats().accepted >= 3);

    int calls = 0;
    PuzzleGenerator cancelled(5);
    auto none = cancelled.next([&calls]() { return ++calls > 3; });
    CHECK(!none.has_value());
}

void testShowcase() {
    std::mt19937_64 rng(77);
    for (int i = 0; i < 3; i++) {
        auto s = makeMateShowcase(rng);
        CHECK(s.has_value());
        if (!s) continue;
        bb::Position pos;
        CHECK(pos.setFen(s->fenBefore));
        bb::Mv m = pos.parseUci(s->mateMoveUci);
        CHECK(!m.isNull());
        pos.makeMove(m);
        CHECK(pos.isCheckmate());
    }
}

void testWorkerLifecycle() {
    PuzzleWorker worker;
    uint64_t all = (1ULL << BUCKET_COUNT) - 1;
    worker.start(99, {}, all);
    CHECK(worker.running());
    std::vector<Puzzle> got;
    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(240);
    while (got.empty() && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        for (Puzzle& p : worker.drain()) got.push_back(p);
    }
    CHECK(!got.empty());
    for (const Puzzle& p : got) checkPuzzleIsSound(p);
    auto stopStart = std::chrono::steady_clock::now();
    worker.stop();
    double stopSeconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - stopStart).count();
    CHECK(!worker.running());
    CHECK(stopSeconds < 2.0);
    CHECK(worker.produced() >= got.size());

    PuzzleWorker idle;
    idle.start(1, {}, 0);
    idle.stop();
    CHECK(!idle.running());
}

void testPuzzleAppFlow() {
    std::string home = "/tmp/chess_test_home_" + std::to_string(static_cast<long>(getpid()));
    std::string cmd = "mkdir -p " + home;
    CHECK_EQ(std::system(cmd.c_str()), 0);
    setenv("HOME", home.c_str(), 1);

    {
        PuzzleApp app;
        loadPuzzleData(app, "/nonexistent");
        CHECK(app.loaded);
        CHECK_EQ(static_cast<int>(app.bank.size()), 0);
        CHECK(app.profile.attempts() == 0);

        Puzzle a = backRankPuzzle();
        a.themes = themeBit(Theme::Mate);
        app.bank.add(a, false);
        app.bank.add(twoMovePuzzle(), false);
        app.profile.backgroundGeneration = false;

        auto now = PuzzleApp::Clock::now();
        CHECK(startNextPuzzle(app, now));
        CHECK(app.session.active());
        app.session.flush();
        std::string firstId = app.session.puzzle().id;
        std::string expected = app.session.puzzle().moves[1];
        Move m = findMove(app.session, expected);
        CHECK(app.session.submit(m, now) != SubmitResult::Wrong);
        app.session.flush();
        if (!app.session.finished()) {
            Move m2 = findMove(app.session, app.session.puzzle().moves[3]);
            app.session.submit(m2, now);
        }
        CHECK(app.session.finished());
        pumpPuzzles(app, now, true);
        CHECK(app.lastResult.has_value());
        CHECK_EQ(app.profile.solved, 1);
        CHECK(app.lastResult->playerAfter > app.lastResult->playerBefore);
        CHECK(app.bank.find(firstId)->plays == 1);
        CHECK(!app.profile.recent.empty());

        CHECK(startNextPuzzle(app, now));
        CHECK(app.session.puzzle().id != firstId);
        app.session.flush();
        app.session.forfeit();
        pumpPuzzles(app, now, true);
        CHECK_EQ(app.profile.failed, 1);

        pumpPuzzles(app, now, false);
        CHECK(!app.worker.running());
        savePuzzleData(app);
    }

    PuzzleApp again;
    loadPuzzleData(again, "/nonexistent");
    CHECK_EQ(again.profile.solved, 1);
    CHECK_EQ(again.profile.failed, 1);
    CHECK_EQ(static_cast<int>(again.bank.size()), 2);

    resetPuzzleProgress(again);
    CHECK_EQ(again.profile.attempts(), 0);
    CHECK_EQ(again.profile.shownRating(), 1500);

    std::string cleanup = "rm -rf " + home;
    CHECK_EQ(std::system(cleanup.c_str()), 0);
}


void testRatingCountsOnlyOncePerPuzzle() {
    PuzzleProfile profile;
    Puzzle puzzle = makePuzzle(BACK_RANK_FEN, {"g8h8", "d1d8"}, 1500.0, themeBit(Theme::Mate));
    AttemptResult first = applyAttempt(profile, puzzle, true, 5);
    CHECK(first.counted);
    int ratingAfterFirst = profile.shownRating();
    double puzzleAfterFirst = puzzle.rating.rating;
    int solvedAfterFirst = profile.solved;

    for (int i = 0; i < 50; i++) {
        AttemptResult again = applyAttempt(profile, puzzle, true, 5);
        CHECK(!again.counted);
        CHECK(again.success);
        CHECK_EQ(again.playerAfter, again.playerBefore);
        CHECK_EQ(again.puzzleAfter, again.puzzleBefore);
    }
    CHECK_EQ(profile.shownRating(), ratingAfterFirst);
    CHECK(puzzle.rating.rating == puzzleAfterFirst);
    CHECK_EQ(profile.solved, solvedAfterFirst);
    CHECK_EQ(puzzle.plays, 1);
    CHECK_EQ(static_cast<int>(profile.history.size()), 1);

    Puzzle failedOne = makePuzzle(BACK_RANK_FEN, {"g8h8", "d1d8"}, 1500.0);
    failedOne.id = "failed1";
    applyAttempt(profile, failedOne, false, 5);
    int ratingAfterFail = profile.shownRating();
    AttemptResult retry = applyAttempt(profile, failedOne, true, 5);
    CHECK(!retry.counted);
    CHECK(!retry.success);
    CHECK_EQ(profile.shownRating(), ratingAfterFail);
    CHECK(profile.priorOf("failed1") == PriorResult::Failed);
    CHECK_EQ(profile.failed, 1);
}

void testBankPrefersUnattemptedPuzzles() {
    PuzzleBank bank;
    std::mt19937_64 rng(4);
    std::map<std::string, char> attempted;
    for (int i = 0; i < 5; i++) {
        Puzzle p = backRankPuzzle();
        p.id = "p" + std::to_string(i);
        p.rating.rating = 1000.0;
        bank.add(p, false);
    }
    attempted["p0"] = 'S';
    attempted["p1"] = 'F';
    attempted["p2"] = 'S';
    PuzzleQuery q;
    q.targetRating = 1000.0;
    q.window = 100;
    q.attempted = &attempted;
    for (int i = 0; i < 60; i++) {
        const Puzzle* p = bank.pick(q, rng);
        CHECK(p != nullptr);
        if (p) CHECK(p->id == "p3" || p->id == "p4");
    }
    attempted["p3"] = 'S';
    attempted["p4"] = 'F';
    const Puzzle* review = bank.pick(q, rng);
    CHECK(review != nullptr);
    CHECK_EQ(bank.countNear(1000.0, 100, 0, &attempted), 0);
    CHECK_EQ(bank.countNear(1000.0, 100, 0, nullptr), 5);
}

void testLockedSession() {
    using Clock = PuzzleSession::Clock;
    PuzzleSession s;
    CHECK(s.start(backRankPuzzle(), Clock::now()));
    s.setLocked(true);
    s.flush();
    CHECK(s.locked());
    CHECK(s.submit(findMove(s, "d1d8"), Clock::now()) == SubmitResult::Rejected);
    CHECK(!s.hint());
    s.reveal(Clock::now());
    s.flush();
    CHECK(s.finished());
    CHECK(s.start(backRankPuzzle(), Clock::now()));
    CHECK(!s.locked());
}

void testSubmitRejectsIllegalMoves() {
    using Clock = PuzzleSession::Clock;
    PuzzleSession s;
    s.start(backRankPuzzle(), Clock::now());
    s.flush();
    CHECK(s.submit(Move{}, Clock::now()) == SubmitResult::Rejected);
    Move bogus;
    bogus.from = squareFromString("a1");
    bogus.to = squareFromString("a8");
    CHECK(s.submit(bogus, Clock::now()) == SubmitResult::Rejected);
    CHECK(!s.failed());
    CHECK(s.solverToMove());
    CHECK(s.submit(findMove(s, "d1d8"), Clock::now()) == SubmitResult::Solved);
}

void testHintCountsImmediately() {
    using Clock = PuzzleSession::Clock;
    PuzzleSession s;
    s.start(backRankPuzzle(), Clock::now());
    s.flush();
    CHECK(s.hint());
    auto outcome = s.takeOutcome();
    CHECK(outcome.has_value() && !*outcome);
}

void testReplayDoesNotFarmRating() {
    std::string home = "/tmp/chess_test_farm_" + std::to_string(static_cast<long>(getpid()));
    CHECK_EQ(std::system(("mkdir -p " + home).c_str()), 0);
    setenv("HOME", home.c_str(), 1);

    PuzzleApp app;
    loadPuzzleData(app, "/nonexistent");
    Puzzle only = backRankPuzzle();
    only.themes = themeBit(Theme::Mate);
    app.bank.add(only, false);
    app.profile.backgroundGeneration = false;
    auto now = PuzzleApp::Clock::now();

    CHECK(startNextPuzzle(app, now));
    app.session.flush();
    CHECK(app.priorStatus == PriorResult::None);
    CHECK(app.session.submit(findMove(app.session, "d1d8"), now) == SubmitResult::Solved);
    pumpPuzzles(app, now, true);
    CHECK(app.lastResult.has_value() && app.lastResult->counted);
    int ratingOnce = app.profile.shownRating();
    CHECK(ratingOnce > 1500);
    CHECK(app.priorStatus == PriorResult::Solved);

    for (int i = 0; i < 20; i++) {
        CHECK(startNextPuzzle(app, now));
        app.session.flush();
        CHECK(app.priorStatus == PriorResult::Solved);
        CHECK(!app.session.locked());
        CHECK(app.session.submit(findMove(app.session, "d1d8"), now) == SubmitResult::Solved);
        pumpPuzzles(app, now, true);
        CHECK(!app.lastResult.has_value());
    }
    CHECK_EQ(app.profile.shownRating(), ratingOnce);
    CHECK_EQ(app.profile.solved, 1);
    CHECK_EQ(app.bank.find(only.id)->plays, 1);

    resetPuzzleProgress(app);
    CHECK(startNextPuzzle(app, now));
    CHECK(app.priorStatus == PriorResult::None);

    std::string failedId = app.session.puzzle().id;
    app.session.flush();
    CHECK(app.session.submit(findMove(app.session, "g1f1"), now) == SubmitResult::Wrong);
    pumpPuzzles(app, now, true);
    CHECK_EQ(app.profile.failed, 1);
    CHECK(startNextPuzzle(app, now));
    CHECK(app.priorStatus == PriorResult::Failed);
    CHECK(app.session.locked());
    app.session.flush();
    CHECK(app.session.submit(findMove(app.session, "d1d8"), now) == SubmitResult::Rejected);
    int ratingAfterFail = app.profile.shownRating();
    app.session.reveal(now);
    app.session.flush();
    pumpPuzzles(app, now, true);
    CHECK_EQ(app.profile.shownRating(), ratingAfterFail);
    CHECK_EQ(app.profile.failed, 1);
    CHECK(app.profile.priorOf(failedId) == PriorResult::Failed);

    savePuzzleData(app);
    PuzzleApp reloaded;
    loadPuzzleData(reloaded, "/nonexistent");
    CHECK(reloaded.profile.priorOf(failedId) == PriorResult::Failed);

    CHECK_EQ(std::system(("rm -rf " + home).c_str()), 0);
}

void testGeneratorReport() {
    PuzzleApp app;
    Puzzle p = backRankPuzzle();
    app.bank.add(p, false);
    app.profile.backgroundGeneration = false;
    std::vector<std::string> lines = generatorReport(app);
    CHECK(lines.size() >= 4);
    bool off = false, near = false, bank = false;
    for (const auto& l : lines) {
        if (l.find("Off") != std::string::npos) off = true;
        if (l.find("Near you") != std::string::npos) near = true;
        if (l.find("Bank") != std::string::npos) bank = true;
    }
    CHECK(off && near && bank);
    CHECK_EQ(unattemptedNear(app), 0);
    app.profile.rating.rating = 600.0;
    CHECK_EQ(unattemptedNear(app), 1);
    app.profile.attempted[p.id] = 'S';
    CHECK_EQ(unattemptedNear(app), 0);
}

void testWorkerLiveStats() {
    PuzzleWorker worker;
    worker.start(5, {}, (1ULL << BUCKET_COUNT) - 1);
    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(240);
    while (worker.positionsScanned() == 0 && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    CHECK(worker.positionsScanned() > 0);
    CHECK(worker.runningSeconds() >= 0);
    CHECK(worker.wantedBuckets() != 0);
    worker.stop();
    CHECK_EQ(worker.runningSeconds(), 0);
}

std::string writeTemp(const char* name, const std::string& content) {
    std::string path = tempPath(name);
    FILE* f = std::fopen(path.c_str(), "w");
    if (f) {
        std::fputs(content.c_str(), f);
        std::fclose(f);
    }
    return path;
}

void testProfileRejectsNonFiniteValues() {
    for (const char* bad : {"nan", "inf", "-inf", "1e999", "NaN"}) {
        std::string path = writeTemp("nonfinite", std::string("rating=") + bad + "\ndeviation=" + bad + "\nvolatility=" + bad + "\n");
        PuzzleProfile p;
        CHECK(loadProfile(p, path));
        CHECK(std::isfinite(p.rating.rating));
        CHECK(std::isfinite(p.rating.deviation));
        CHECK(std::isfinite(p.rating.volatility));
        CHECK(p.rating.deviation >= glicko2::MIN_DEVIATION && p.rating.deviation <= glicko2::MAX_DEVIATION);
        Puzzle puzzle = makePuzzle(BACK_RANK_FEN, {"g8h8", "d1d8"}, 1500.0);
        applyAttempt(p, puzzle, true, 10);
        CHECK(p.shownRating() >= MIN_PUZZLE_RATING && p.shownRating() <= MAX_PUZZLE_RATING);
        CHECK(std::isfinite(puzzle.rating.rating));
        std::remove(path.c_str());
    }

    PuzzleProfile poisoned;
    poisoned.rating.rating = std::nan("");
    poisoned.rating.deviation = std::nan("");
    Puzzle puzzle = makePuzzle(BACK_RANK_FEN, {"g8h8", "d1d8"}, 1500.0);
    applyAttempt(poisoned, puzzle, true, 5);
    CHECK(std::isfinite(poisoned.rating.rating));
    CHECK(std::isfinite(poisoned.rating.deviation));
    CHECK(poisoned.shownRating() >= MIN_PUZZLE_RATING);

    Puzzle fromBank;
    CHECK(!parsePuzzleLine("id1|" + std::string(BACK_RANK_FEN) + "|g8h8 d1d8|mate|nan", fromBank));
    CHECK(!parsePuzzleLine("id1|" + std::string(BACK_RANK_FEN) + "|g8h8 d1d8|mate|inf", fromBank));
    CHECK(parsePuzzleLine("id1|" + std::string(BACK_RANK_FEN) + "|g8h8 d1d8|mate|900|nan|nan|0", fromBank));
    CHECK(std::isfinite(fromBank.rating.deviation) && std::isfinite(fromBank.rating.volatility));
}

void testProfileIntegersAreClamped() {
    std::string path = writeTemp("bigints", "solved=99999999999\nfailed=-99999999999\nstreak=2147483648\nseconds=99999999999999\n");
    PuzzleProfile p;
    CHECK(loadProfile(p, path));
    CHECK_EQ(p.solved, INT_MAX);
    CHECK_EQ(p.failed, 0);
    CHECK_EQ(p.streak, INT_MAX);
    CHECK(p.totalSeconds >= 0);
    std::remove(path.c_str());
}

void testBackgroundGenerationDefaultsToOff() {
    PuzzleProfile fresh;
    CHECK(!fresh.backgroundGeneration);
    std::string path = writeTemp("oldkey", "background=on\nrating=1600\n");
    PuzzleProfile p;
    CHECK(loadProfile(p, path));
    CHECK(!p.backgroundGeneration);
    std::remove(path.c_str());

    p.backgroundGeneration = true;
    std::string saved = tempPath("bgsave");
    CHECK(saveProfile(p, saved));
    PuzzleProfile q;
    CHECK(loadProfile(q, saved));
    CHECK(q.backgroundGeneration);
    std::remove(saved.c_str());
}

void testTruncatedProfileKeepsDefaults() {
    std::string path = writeTemp("trunc", "rating=1710\ndevia");
    PuzzleProfile p;
    CHECK(loadProfile(p, path));
    CHECK_EQ(p.shownRating(), 1710);
    CHECK(p.rating.deviation == 500.0);
    CHECK_EQ(p.solved, 0);
    std::remove(path.c_str());
    std::string empty = writeTemp("empty", "");
    PuzzleProfile e;
    CHECK(loadProfile(e, empty));
    CHECK_EQ(e.shownRating(), 1500);
    std::remove(empty.c_str());
}

void testCommitTempFile() {
    std::string tmp = writeTemp("commit_tmp", "hello");
    std::string dst = tempPath("commit_dst");
    CHECK(commitTempFile(tmp, dst));
    FILE* f = std::fopen(dst.c_str(), "r");
    CHECK(f != nullptr);
    if (f) {
        char buf[16] = {};
        CHECK(std::fgets(buf, sizeof buf, f) != nullptr);
        CHECK_EQ(std::string(buf), std::string("hello"));
        std::fclose(f);
    }
    std::remove(dst.c_str());
    CHECK(!commitTempFile("/nonexistent/tmp_file", dst));
    std::string tmp2 = writeTemp("commit_tmp2", "x");
    CHECK(!commitTempFile(tmp2, "/nonexistent/dir/final.txt"));
    CHECK(std::fopen(tmp2.c_str(), "r") == nullptr);
}

void testBackgroundWorkerRunsOutsidePuzzleScreens() {
    std::string home = "/tmp/chess_test_bg_" + std::to_string(static_cast<long>(getpid()));
    CHECK_EQ(std::system(("mkdir -p " + home).c_str()), 0);
    setenv("HOME", home.c_str(), 1);

    PuzzleApp app;
    loadPuzzleData(app, "/nonexistent");
    auto now = PuzzleApp::Clock::now();

    app.profile.backgroundGeneration = false;
    refreshWorker(app);
    CHECK(!app.worker.running());
    pumpPuzzles(app, now, false);
    CHECK(!app.worker.running());

    app.profile.backgroundGeneration = true;
    pumpPuzzles(app, now + std::chrono::seconds(2), false);
    CHECK(app.worker.running());
    CHECK(app.worker.threadCount() >= 1);
    std::vector<std::string> report = generatorReport(app);
    bool sawThreads = false;
    for (const auto& l : report) if (l.find("Threads") != std::string::npos) sawThreads = true;
    CHECK(sawThreads);

    app.profile.backgroundGeneration = false;
    pumpPuzzles(app, now + std::chrono::seconds(4), false);
    CHECK(!app.worker.running());

    CHECK_EQ(std::system(("rm -rf " + home).c_str()), 0);
}

void testWorkerUsesSeveralThreadsWithoutDuplicates() {
    PuzzleWorker worker;
    worker.start(123, {}, (1ULL << BUCKET_COUNT) - 1, 3);
    CHECK_EQ(worker.threadCount(), 3);
    CHECK(worker.running());
    std::vector<Puzzle> got;
    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(240);
    while (got.size() < 2 && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        for (Puzzle& p : worker.drain()) got.push_back(p);
    }
    CHECK(got.size() >= 2);
    for (size_t i = 0; i < got.size(); i++) {
        for (size_t j = i + 1; j < got.size(); j++) CHECK(got[i].id != got[j].id);
    }
    worker.stop();
    CHECK(!worker.running());
    CHECK(PuzzleWorker::defaultThreadCount() >= 1 && PuzzleWorker::defaultThreadCount() <= 8);
}

void testRandomTacticalPositionsAreValid() {
    PuzzleGenerator generator(21);
    int made = 0;
    for (int i = 0; i < 400; i++) {
        std::string fen;
        if (!generator.randomTacticalPosition(fen)) continue;
        bb::Position pos;
        CHECK(pos.setFen(fen));
        made++;
        CHECK_EQ(bb::popcount(pos.pieces(bb::WHITE_SIDE, bb::KING_K)), 1);
        CHECK_EQ(bb::popcount(pos.pieces(bb::BLACK_SIDE, bb::KING_K)), 1);
        CHECK((pos.piecesOfKind(bb::PAWN_K) & (bb::RANK_1_BB | bb::RANK_8_BB)) == 0);
        CHECK(pos.pieceCount() >= 3 && pos.pieceCount() <= 18);
    }
    CHECK(made > 300);
}

void testRetroMoveRebuildsThePosition() {
    PuzzleGenerator generator(8);
    std::mt19937_64 rng(4);
    int rebuilt = 0;
    for (int i = 0; i < 300 && rebuilt < 40; i++) {
        std::string fen;
        if (!generator.randomTacticalPosition(fen)) continue;
        bb::Position pos;
        if (!pos.setFen(fen)) continue;
        std::string before, uci;
        if (!PuzzleGenerator::retroMove(pos, rng, before, uci)) continue;
        bb::Position q;
        CHECK(q.setFen(before));
        bb::Mv m = q.parseUci(uci);
        CHECK(!m.isNull());
        q.makeMove(m);
        CHECK_EQ(q.fen().substr(0, q.fen().find(' ')), pos.fen().substr(0, pos.fen().find(' ')));
        CHECK_EQ(q.side(), pos.side());
        rebuilt++;
    }
    CHECK(rebuilt >= 20);
}

void testMateRatingEstimateGrowsWithLength() {
    int previous = 0;
    for (int k = 2; k <= 6; k++) {
        int rating = PuzzleGenerator::estimateMateRating(k);
        CHECK(rating > previous + 200);
        CHECK(rating >= MIN_PUZZLE_RATING && rating <= 2800);
        previous = rating;
    }
}

void testSyntheticSourceMakesSoundPuzzles() {
    GeneratorConfig cfg;
    cfg.syntheticShare = 100;
    PuzzleGenerator generator(4242, cfg);
    std::vector<Puzzle> got;
    for (int i = 0; i < 4; i++) {
        auto p = generator.next(nullptr);
        CHECK(p.has_value());
        if (!p) break;
        checkPuzzleIsSound(*p);
        CHECK(hasTheme(p->themes, Theme::Mate));
        CHECK(!hasTheme(p->themes, Theme::MateIn1));
        got.push_back(*p);
    }
    for (size_t i = 0; i < got.size(); i++)
        for (size_t j = i + 1; j < got.size(); j++) CHECK(got[i].id != got[j].id);
    CHECK(generator.stats().candidates >= 4);
}

void testGeneratedMatesNeverHaveEqualAlternatives() {
    GeneratorConfig cfg;
    cfg.syntheticShare = 100;
    PuzzleGenerator generator(777, cfg);
    bb::Searcher searcher(18);
    int multi = 0;
    for (int i = 0; i < 12; i++) {
        auto p = generator.next(nullptr);
        CHECK(p.has_value());
        if (!p) break;
        bb::Position pos;
        CHECK(pos.setFen(p->fen));
        for (size_t step = 0; step < p->moves.size(); step++) {
            bb::Mv m = pos.parseUci(p->moves[step]);
            if (step % 2 == 1) {
                int remaining = (static_cast<int>(p->moves.size()) - static_cast<int>(step) + 1) / 2;
                searcher.newGame();
                bb::SearchResult r = searcher.search(pos, bb::SearchLimits{2 * remaining + 3, 2000000, true});
                if (r.score >= bb::MATE_BOUND && bb::mateMovesFromScore(r.score) > 1) {
                    multi++;
                    bb::MoveList ml;
                    pos.generate(ml, false);
                    for (bb::Mv other : ml) {
                        if (other == m) continue;
                        int v = searcher.scoreMove(pos, other, 2 * remaining + 3, r.score - 1, r.score, 1000000, true);
                        CHECK(v < r.score);
                    }
                }
            }
            pos.makeMove(m);
        }
    }
    CHECK(multi >= 1);
}

void testRatingFilterAppliesToGeneratedPuzzles() {
    GeneratorConfig cfg;
    cfg.syntheticShare = 100;
    PuzzleGenerator generator(31, cfg);
    generator.setRatingFilter([](int rating) { return rating >= 1100; });
    for (int i = 0; i < 2; i++) {
        auto p = generator.next(nullptr);
        CHECK(p.has_value());
        if (p) CHECK(p->rating.rating >= 1100.0);
    }
}

void testWantedRangeWidens() {
    PuzzleApp app;
    Puzzle p = backRankPuzzle();
    p.rating.rating = 600.0;
    app.bank.add(p, false);
    app.profile.rating.rating = 2000.0;
    app.profile.difficulty = DifficultyMode::Hardest;
    CHECK(!app.widened);
    widenWantedRange(app);
    CHECK(app.widened);
    CHECK_EQ(app.worker.wantedBuckets(), app.bank.wantedBuckets());
    bool mentionsWidened = false;
    for (const auto& line : generatorReport(app)) if (line.find("widened") != std::string::npos) mentionsWidened = true;
    CHECK(!mentionsWidened);
}

void testShippedSeedIsValid() {
    std::string file = __FILE__;
    std::string dir = file.substr(0, file.find_last_of('/') == std::string::npos ? 0 : file.find_last_of('/'));
    std::string path = dir + "/../../puzzles/seed_puzzles.txt";
    FILE* probe = std::fopen(path.c_str(), "r");
    if (!probe) return;
    std::fclose(probe);
    PuzzleBank bank;
    CHECK(bank.loadFile(path, false));
    int lines = 0;
    FILE* f = std::fopen(path.c_str(), "r");
    char buf[4096];
    while (std::fgets(buf, sizeof buf, f)) lines++;
    std::fclose(f);
    CHECK_EQ(static_cast<int>(bank.size()), lines);
    CHECK(bank.size() >= 300);
    for (const Puzzle& p : bank.all()) {
        bb::Position pos;
        CHECK(pos.setFen(p.fen));
        for (const std::string& uci : p.moves) {
            bb::Mv m = pos.parseUci(uci);
            CHECK(!m.isNull());
            if (m.isNull()) break;
            pos.makeMove(m);
        }
        if (hasTheme(p.themes, Theme::Mate)) CHECK(pos.isCheckmate());
    }
    int high = 0;
    for (const Puzzle& p : bank.all()) if (p.rating.rating >= 1300.0) high++;
    CHECK(high >= 20);
}

void testStatsLines() {
    PuzzleApp app;
    Puzzle puzzle = backRankPuzzle();
    puzzle.themes = themeBit(Theme::Mate);
    app.bank.add(puzzle, false);
    applyAttempt(app.profile, puzzle, true, 8);
    std::vector<std::string> lines = puzzleStatsLines(app);
    CHECK(lines.size() > 8);
    bool hasRating = false, hasTheme = false, hasBank = false;
    for (const auto& l : lines) {
        if (l.find("Rating") == 0) hasRating = true;
        if (l.find("Mate") != std::string::npos) hasTheme = true;
        if (l.find("Puzzle bank") == 0) hasBank = true;
    }
    CHECK(hasRating);
    CHECK(hasTheme);
    CHECK(hasBank);
    CHECK(sparkline({}, 10).empty());
    CHECK(!sparkline({1500, 1510, 1490, 1520}, 10).empty());
    CHECK(ratingText(glicko2::Rating{}).find("provisional") != std::string::npos);
}

}

int main() {
    testGlicko2PaperExample();
    testGlicko2Behaviour();
    testThemeStrings();
    testThemeDetection();
    testDifficultyEstimate();
    testPuzzleSerialization();
    testBank();
    testBankPersistence();
    testProfileAttempts();
    testProfileConvergence();
    testProfilePersistence();
    testSessionSolve();
    testSessionWrongHintReveal();
    testSessionAcceptsAnyMate();
    testGeneratorBuildsKnownTactic();
    testShowcase();
    testStatsLines();
    testPuzzleAppFlow();
    testRatingCountsOnlyOncePerPuzzle();
    testBankPrefersUnattemptedPuzzles();
    testLockedSession();
    testSubmitRejectsIllegalMoves();
    testHintCountsImmediately();
    testReplayDoesNotFarmRating();
    testGeneratorReport();
    testShippedSeedIsValid();
    testRandomTacticalPositionsAreValid();
    testRetroMoveRebuildsThePosition();
    testMateRatingEstimateGrowsWithLength();
    testWantedRangeWidens();
    testProfileRejectsNonFiniteValues();
    testProfileIntegersAreClamped();
    testBackgroundGenerationDefaultsToOff();
    testTruncatedProfileKeepsDefaults();
    testCommitTempFile();
    testBackgroundWorkerRunsOutsidePuzzleScreens();
    testGeneratorSelfPlay();
    testSyntheticSourceMakesSoundPuzzles();
    testGeneratedMatesNeverHaveEqualAlternatives();
    testRatingFilterAppliesToGeneratedPuzzles();
    testWorkerLifecycle();
    testWorkerLiveStats();
    testWorkerUsesSeveralThreadsWithoutDuplicates();
    return testing::finish("test_puzzle");
}
