// puzzle_generator.cpp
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
#include "puzzle_generator.hpp"
#include "bb_eval.hpp"
#include "puzzle_difficulty.hpp"
#include "puzzle_themes.hpp"
#include <algorithm>
#include <cmath>

namespace chess::puzzle {

using namespace chess::bb;

namespace {

const char* const BOOK[] = {
    "e2e4 e7e5 g1f3 b8c6 f1b5 a7a6 b5a4 g8f6 e1g1",
    "e2e4 e7e5 g1f3 b8c6 f1c4 f8c5 c2c3 g8f6",
    "e2e4 c7c5 g1f3 d7d6 d2d4 c5d4 f3d4 g8f6 b1c3 a7a6",
    "e2e4 c7c5 g1f3 b8c6 d2d4 c5d4 f3d4 g8f6 b1c3 e7e5",
    "e2e4 e7e6 d2d4 d7d5 b1c3 g8f6",
    "e2e4 c7c6 d2d4 d7d5 b1c3 d5e4 c3e4 c8f5",
    "d2d4 d7d5 c2c4 e7e6 b1c3 g8f6 c1g5 f8e7",
    "d2d4 g8f6 c2c4 g7g6 b1c3 f8g7 e2e4 d7d6",
    "d2d4 g8f6 c2c4 e7e6 b1c3 f8b4",
    "d2d4 d7d5 c2c4 c7c6 g1f3 g8f6 b1c3 d5c4",
    "c2c4 e7e5 b1c3 g8f6 g1f3 b8c6",
    "g1f3 d7d5 g2g3 g8f6 f1g2 e7e6 e1g1",
    "e2e4 d7d6 d2d4 g8f6 b1c3 g7g6",
    "e2e4 e7e5 g1f3 g8f6 f3e5 d7d6 e5f3 f6e4",
    "e2e4 e7e5 b1c3 g8f6 f1c4 f6e4",
    "d2d4 d7d5 g1f3 g8f6 c1f4 e7e6 e2e3",
    "e2e4 e7e5 f2f4 e5f4 g1f3 g7g5",
    "d2d4 f7f5 g2g3 g8f6 f1g2 g7g6",
    "e2e4 g7g6 d2d4 f8g7 b1c3 d7d6",
    "e2e4 e7e5 g1f3 b8c6 d2d4 e5d4 f3d4 g8f6",
    "d2d4 d7d5 e2e4 d5e4 b1c3 g8f6",
    "g1f3 g8f6 c2c4 b7b6 g2g3 c8b7 f1g2 e7e6",
    "e2e4 c7c5 b1c3 b8c6 g2g3 g7g6 f1g2 f8g7",
    "e2e4 e7e5 g1f3 b8c6 f1b5 g8f6 e1g1 f6e4",
};

constexpr int BOOK_COUNT = static_cast<int>(sizeof(BOOK) / sizeof(BOOK[0]));

std::vector<std::string> splitWords(const std::string& s) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : s) {
        if (c == ' ') {
            if (!cur.empty()) out.push_back(cur);
            cur.clear();
        } else {
            cur += c;
        }
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

}

PuzzleGenerator::PuzzleGenerator(uint64_t seed, GeneratorConfig config)
    : cfg_(config), rng_(seed), player_(16), scanner_(18), analyst_(20) {}

Mv PuzzleGenerator::chooseMove(Position& pos, int depth, int temperature, bool wild) {
    MoveList ml;
    pos.generate(ml, false);
    if (ml.size() == 0) return NULL_MV;
    std::vector<int> scores(ml.size());
    int best = -INF_SCORE;
    for (int i = 0; i < ml.size(); i++) {
        scores[i] = player_.scoreMove(pos, ml.moves[i], depth, -INF_SCORE, INF_SCORE, 1500, false);
        best = std::max(best, scores[i]);
    }
    if (best >= MATE_BOUND) {
        for (int i = 0; i < ml.size(); i++) if (scores[i] == best) return ml.moves[i];
    }
    int floor = wild ? best - 450 : best - 1000;
    std::vector<double> weights(ml.size());
    double total = 0.0;
    for (int i = 0; i < ml.size(); i++) {
        double w = 0.0;
        if (scores[i] >= floor && scores[i] > -MATE_BOUND) {
            w = wild ? 1.0 : std::exp(static_cast<double>(scores[i] - best) / temperature);
        }
        weights[i] = w;
        total += w;
    }
    if (total <= 0.0) return ml.moves[0];
    std::uniform_real_distribution<double> dist(0.0, total);
    double pick = dist(rng_);
    for (int i = 0; i < ml.size(); i++) {
        pick -= weights[i];
        if (pick <= 0.0) return ml.moves[i];
    }
    return ml.moves[ml.size() - 1];
}

PuzzleGenerator::Unique PuzzleGenerator::analyzeUnique(Position& pos, int depth, uint64_t nodes, bool reliable,
                                                       bool equality, int margin, bool minimal) {
    Unique u;
    MoveList ml;
    pos.generate(ml, false);
    u.legalMoves = ml.size();
    if (ml.size() < 2) return u;

    SearchLimits lim;
    lim.depth = depth;
    lim.nodes = nodes;
    lim.reliable = reliable;
    SearchResult r = analyst_.search(pos, lim);
    if (r.best.isNull() || r.depth < (minimal ? 3 : cfg_.minVerifyDepth)) {
        if (!(r.score >= MATE_BOUND && !r.best.isNull())) return u;
    }
    u.best = r.best;
    u.score = r.score;
    u.depth = r.depth;
    u.mate = r.score >= MATE_BOUND;

    int solve = r.depth;
    for (int d = static_cast<int>(r.perDepth.size()) - 1; d >= 0; d--) {
        if (r.perDepth[d].best == r.best) solve = d + 1;
        else break;
    }
    u.solveDepth = std::max(1, solve);

    if (equality) {
        if (r.score < -80 || r.score > 80) return u;
    } else if (!u.mate && r.score < 150) {
        return u;
    }

    int breadth = 1;
    uint64_t budget = std::max<uint64_t>(nodes / 2, 20000);
    for (Mv m : ml) {
        if (m == r.best) continue;
        if (u.mate) {
            int v = analyst_.scoreMove(pos, m, depth, r.score - 1, r.score, budget, reliable);
            if (analyst_.aborted()) return u;
            if (v >= r.score) {
                breadth++;
                if (breadth > 3) return u;
            }
        } else {
            int v = analyst_.scoreMove(pos, m, depth, r.score - margin - 1, r.score - margin, budget, reliable);
            if (analyst_.aborted()) return u;
            if (v >= r.score - margin) return u;
        }
    }
    u.breadth = breadth;
    u.ok = true;
    return u;
}

int PuzzleGenerator::gapTier(Position& pos, Mv best, int score, int depth) {
    MoveList ml;
    pos.generate(ml, false);
    static const int tiers[] = {1000, 600, 300};
    for (int tier : tiers) {
        bool allBelow = true;
        for (Mv m : ml) {
            if (m == best) continue;
            int v = analyst_.scoreMove(pos, m, depth, score - tier - 1, score - tier, 40000, true);
            if (v >= score - tier) { allBelow = false; break; }
        }
        if (allBelow) return tier;
    }
    return 150;
}

std::optional<Puzzle> PuzzleGenerator::buildFrom(Position before, Mv blunder, bool equality, bool cheap) {
    Position cur = before;
    std::vector<std::string> line;
    line.push_back(cur.toUci(blunder));
    cur.makeMove(blunder);
    if (cur.isCheckmate() || !cur.hasLegalMove()) return std::nullopt;

    const int solverSide = cur.side();
    const Position startOfSolving = cur;
    const std::string startFen = before.fen();
    const int margin = equality ? 250 : 150;
    const bool reliable = !cheap;
    const int depth = cheap ? cfg_.scanDepth : cfg_.verifyDepth;
    const uint64_t nodes = cheap ? cfg_.scanNodes : cfg_.verifyNodes;

    int solverMoves = 0;
    bool endedInMate = false;
    bool startMate = false;
    Unique first;

    while (solverMoves < cfg_.maxSolverMoves) {
        if (cancelled()) return std::nullopt;
        Unique u = analyzeUnique(cur, depth, nodes, reliable, equality, margin, cheap);
        if (!u.ok) break;
        if (solverMoves == 0) {
            first = u;
            startMate = u.mate;
        }
        line.push_back(cur.toUci(u.best));
        cur.makeMove(u.best);
        solverMoves++;
        if (cur.isCheckmate()) {
            endedInMate = true;
            break;
        }
        if (!cur.hasLegalMove() || cur.isDrawByRule()) return std::nullopt;
        SearchLimits lim;
        lim.depth = depth;
        lim.nodes = cheap ? nodes : nodes / 2;
        lim.reliable = reliable;
        SearchResult reply = analyst_.search(cur, lim);
        if (reply.best.isNull() || cancelled()) return std::nullopt;
        line.push_back(cur.toUci(reply.best));
        cur.makeMove(reply.best);
        if (cur.isCheckmate()) return std::nullopt;
    }

    if (cancelled() || solverMoves == 0) return std::nullopt;
    if (line.size() % 2 == 1) line.pop_back();
    if (startMate && !endedInMate) return std::nullopt;

    Position tail;
    tail.setFen(startFen);
    for (const std::string& uci : line) tail.makeMove(tail.parseUci(uci));

    int finalScore = MATE_SCORE;
    if (!endedInMate) {
        SearchLimits lim;
        lim.depth = 6;
        lim.nodes = 200000;
        SearchResult fr = analyst_.search(tail, lim);
        if (cancelled()) return std::nullopt;
        finalScore = (tail.side() == solverSide) ? fr.score : -fr.score;
        if (equality ? finalScore < -80 : finalScore < 150) return std::nullopt;
    }

    Puzzle p;
    p.fen = startFen;
    p.moves = line;
    p.id = makePuzzleId(p.fen, p.moves);

    ThemeContext tc;
    tc.finalScoreCp = finalScore;
    tc.equalityKind = equality;
    p.themes = detectThemes(p.fen, p.moves, tc);

    DifficultyFeatures df;
    df.solveDepth = first.solveDepth;
    df.solverMoves = solverMoves;
    df.legalMoves = first.legalMoves;
    df.pieceCount = startOfSolving.pieceCount();
    df.breadth = first.breadth;
    df.mate = endedInMate;
    df.equality = equality;
    df.themes = p.themes;
    Mv firstMove = startOfSolving.parseUci(line[1]);
    Position probe = startOfSolving;
    df.firstCapture = firstMove.isCapture();
    df.firstCheck = probe.givesCheck(firstMove);
    df.quiet = !df.firstCapture && !df.firstCheck && !firstMove.isPromotion();
    if (cheap) df.gapCp = 300;
    else df.gapCp = endedInMate ? 1000 : gapTier(probe, firstMove, first.score, std::min(first.depth, cfg_.verifyDepth));

    p.rating.rating = estimateRating(df);
    p.rating.deviation = 220.0;
    p.rating.volatility = 0.06;
    p.plays = 0;
    return p;
}

std::optional<Puzzle> PuzzleGenerator::build(const std::string& fenBeforeBlunder, const std::string& blunderUci, bool equality) {
    Position pos;
    if (!pos.setFen(fenBeforeBlunder)) return std::nullopt;
    Mv blunder = pos.parseUci(blunderUci);
    if (blunder.isNull()) return std::nullopt;
    return buildFrom(pos, blunder, equality, false);
}

void PuzzleGenerator::playAndScan(const CancelFn& cancelled) {
    stats_.games++;
    Position pos;
    pos.setStart();
    analyst_.newGame();
    scanner_.newGame();
    player_.newGame();

    std::vector<Position> before;
    std::vector<Mv> played;

    int bookIndex = static_cast<int>(rng_() % BOOK_COUNT);
    std::vector<std::string> bookMoves = splitWords(BOOK[bookIndex]);
    int bookLimit = std::min<int>(static_cast<int>(bookMoves.size()), 4 + static_cast<int>(rng_() % (bookMoves.size() - 3)));
    for (int i = 0; i < bookLimit; i++) {
        Mv m = pos.parseUci(bookMoves[i]);
        if (m.isNull()) break;
        before.push_back(pos);
        played.push_back(m);
        pos.makeMove(m);
    }
    const int scanFrom = static_cast<int>(played.size()) + 2;

    static const int depths[] = {1, 2, 2, 3};
    static const int hardDepths[] = {2, 3, 3};
    static const int temps[] = {45, 90, 150};
    const bool hardGame = static_cast<int>(rng_() % 100) < cfg_.hardShare;
    const int selfDepth = hardGame ? hardDepths[rng_() % 3] : depths[rng_() % 4];
    const int temperature = temps[rng_() % 3];
    const int wildPercent = 4 + static_cast<int>(rng_() % 7);

    for (int ply = static_cast<int>(played.size()); ply < cfg_.maxPlies; ply++) {
        if (cancelled && cancelled()) return;
        if (!pos.hasLegalMove() || pos.isDrawByRule() || pos.isRepetition()) break;
        bool wild = static_cast<int>(rng_() % 100) < wildPercent;
        Mv m = chooseMove(pos, selfDepth, temperature, wild);
        if (m.isNull()) break;
        before.push_back(pos);
        played.push_back(m);
        pos.makeMove(m);
    }

    const int n = static_cast<int>(played.size());
    std::vector<int> scores(n + 1, 0);
    std::vector<bool> scored(n + 1, false);
    bool equalityTried = false;
    int acceptedHere = 0;
    int hardProbed = 0;
    int lastAcceptedAt = -1000;

    std::vector<Position> after;
    after.reserve(n);
    for (int i = 0; i < n; i++) {
        Position p = before[i];
        p.makeMove(played[i]);
        after.push_back(p);
    }

    auto scoreOf = [&](int idx) {
        if (scored[idx]) return scores[idx];
        Position p = idx == 0 ? before[0] : after[idx - 1];
        SearchLimits lim;
        lim.depth = cfg_.scanDepth;
        lim.nodes = cfg_.scanNodes;
        SearchResult r = scanner_.search(p, lim);
        scores[idx] = r.score;
        scored[idx] = true;
        stats_.positions++;
        if (stats_.positions % 25 == 0) notifyProgress();
        return scores[idx];
    };

    for (int i = scanFrom; i < n; i++) {
        if (cancelled && cancelled()) return;
        const int idx = i;
        Position& p = after[idx - 1];
        if (!p.hasLegalMove() || p.isDrawByRule()) break;
        int s = scoreOf(idx);
        int prev = scoreOf(idx - 1);
        int swing = prev + s;
        bool tactical = (s >= 200 || s >= MATE_BOUND) && swing >= 200 && prev >= -150;
        bool equalityCandidate = false;
        if (!tactical && !equalityTried && std::abs(s) <= 80 && idx >= 12) {
            Mv last = played[idx - 1];
            bool forcing = last.isCapture() || p.inCheck();
            equalityCandidate = forcing && (rng_() % 100) < 30;
        }
        bool hardCandidate = false;
        if (hardGame && !tactical && !equalityCandidate && hardProbed < cfg_.hardProbes && acceptedHere < cfg_.maxPerGame
            && s >= -30 && s < 200 && swing >= 40 && idx - lastAcceptedAt >= cfg_.minGapPlies) {
            hardProbed++;
            SearchLimits probe;
            probe.depth = 8;
            probe.nodes = 250000;
            SearchResult deep = scanner_.search(p, probe);
            if (cancelled && cancelled()) return;
            hardCandidate = deep.depth >= 6 && (deep.score >= 300) && deep.score - s >= 200;
        }
        if (!tactical && !equalityCandidate && !hardCandidate) continue;
        if (acceptedHere >= cfg_.maxPerGame || idx - lastAcceptedAt < cfg_.minGapPlies) continue;
        stats_.candidates++;

        Position b = before[idx - 1];
        Mv blunder = played[idx - 1];
        if (!hardCandidate) {
            std::optional<Puzzle> cheap = buildFrom(b, blunder, equalityCandidate, true);
            if (equalityCandidate) equalityTried = true;
            if (!cheap) continue;
            if (ratingFilter_ && !ratingFilter_(static_cast<int>(cheap->rating.rating))) continue;
            if (known_ && known_(cheap->id)) continue;
        }
        std::optional<Puzzle> full = buildFrom(b, blunder, equalityCandidate, false);
        if (!full) continue;
        if (hardCandidate && ratingFilter_ && !ratingFilter_(static_cast<int>(full->rating.rating))) continue;
        if (known_ && known_(full->id)) continue;
        stats_.accepted++;
        acceptedHere++;
        lastAcceptedAt = idx;
        pending_.push_back(*full);
        notifyProgress();
    }
    notifyProgress();
}

std::optional<Puzzle> PuzzleGenerator::next(const CancelFn& cancelFn) {
    cancel_ = cancelFn;
    auto stopCb = [this]() { return cancel_ && cancel_(); };
    player_.setStopCallback(stopCb);
    scanner_.setStopCallback(stopCb);
    analyst_.setStopCallback(stopCb);
    while (true) {
        if (!pending_.empty()) {
            Puzzle p = pending_.front();
            pending_.pop_front();
            return p;
        }
        if (cancelled()) return std::nullopt;
        playAndScan(cancelFn);
    }
}

}
