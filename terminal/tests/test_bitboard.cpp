// test_bitboard.cpp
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
#include "bb_eval.hpp"
#include "board.hpp"
#include "move_utils.hpp"
#include <algorithm>
#include <random>
#include <set>

using namespace chess;
using namespace chess::bb;

namespace {

void testPerft() {
    struct Case { const char* fen; int depth; uint64_t nodes; };
    const Case cases[] = {
        {"rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", 5, 4865609},
        {"r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 4, 4085603},
        {"8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", 5, 674624},
        {"r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", 4, 422333},
        {"rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8", 4, 2103487},
        {"r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10", 4, 3894594},
    };
    for (const Case& c : cases) {
        Position pos;
        CHECK(pos.setFen(c.fen));
        CHECK_EQ(pos.perft(c.depth), c.nodes);
        CHECK_EQ(pos.fen(), std::string(c.fen));
        CHECK_EQ(pos.key(), pos.computeKey());
    }
}

void testSlidingAttacks() {
    std::mt19937_64 rng(99);
    auto slow = [](int sq, Bitboard occ, bool rook) {
        const int rd[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        const int bd[4][2] = {{1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
        Bitboard res = 0;
        for (int d = 0; d < 4; d++) {
            int f = fileIdx(sq), r = rankIdx(sq);
            const int* dir = rook ? rd[d] : bd[d];
            while (true) {
                f += dir[0];
                r += dir[1];
                if (f < 0 || f > 7 || r < 0 || r > 7) break;
                res |= bit(makeSq(f, r));
                if (occ & bit(makeSq(f, r))) break;
            }
        }
        return res;
    };
    bool allGood = true;
    for (int i = 0; i < 20000; i++) {
        int sq = static_cast<int>(rng() % 64);
        Bitboard occ = rng() & rng();
        if (attacks::rook(sq, occ) != slow(sq, occ, true)) allGood = false;
        if (attacks::bishop(sq, occ) != slow(sq, occ, false)) allGood = false;
    }
    CHECK(allGood);
}

void testMakeUnmakeAndKeys() {
    std::mt19937_64 rng(5);
    for (int game = 0; game < 60; game++) {
        Position pos;
        pos.setStart();
        for (int ply = 0; ply < 120; ply++) {
            MoveList ml;
            pos.generate(ml, false);
            if (ml.size() == 0) break;
            std::string before = pos.fen();
            uint64_t key = pos.key();
            Mv m = ml.moves[rng() % ml.size()];
            pos.makeMove(m);
            CHECK_EQ(pos.key(), pos.computeKey());
            Position reloaded;
            CHECK(reloaded.setFen(pos.fen()));
            CHECK_EQ(reloaded.key(), pos.key());
            pos.unmakeMove();
            CHECK_EQ(pos.fen(), before);
            CHECK_EQ(pos.key(), key);
            pos.makeMove(m);
        }
    }
}

void testAgreesWithMailboxBoard() {
    std::mt19937_64 rng(2026);
    int positions = 0;
    bool mismatch = false;
    for (int game = 0; game < 150 && !mismatch; game++) {
        Board board;
        board.setStartPosition();
        Position pos;
        pos.setStart();
        for (int ply = 0; ply < 100; ply++) {
            std::vector<Move> legal = board.generateLegalMoves();
            MoveList ml;
            pos.generate(ml, false);
            std::set<std::string> a, b;
            for (const Move& m : legal) a.insert(moveToUci(m));
            for (Mv m : ml) b.insert(pos.toUci(m));
            if (a != b || pos.inCheck() != board.isInCheck(board.sideToMove())) {
                std::fprintf(stderr, "disagreement at %s\n", board.toFEN().c_str());
                mismatch = true;
                break;
            }
            positions++;
            if (legal.empty()) break;
            const Move& pick = legal[rng() % legal.size()];
            UndoInfo undo;
            board.makeMove(pick, undo);
            pos.makeMove(pos.parseUci(moveToUci(pick)));
        }
    }
    CHECK(!mismatch);
    CHECK(positions > 5000);
}

void testFenValidation() {
    Position pos;
    std::string error;
    CHECK(!pos.setFen("", &error));
    CHECK(!pos.setFen("8/8/8/8/8/8/8/8 w - - 0 1", &error));
    CHECK(!pos.setFen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBN w KQkq - 0 1", &error));
    CHECK(!pos.setFen("4k3/8/8/8/8/8/4Q3/4K3 w - - 0 1", &error));
    CHECK(pos.setFen("4k3/8/8/8/8/8/8/4K2R w K - 0 1"));
    CHECK_EQ(pos.fen(), std::string("4k3/8/8/8/8/8/8/4K2R w K - 0 1"));
    CHECK(pos.setFen("4k3/8/8/8/8/8/8/4K2R w KQkq - 0 1"));
    CHECK_EQ(pos.fen(), std::string("4k3/8/8/8/8/8/8/4K2R w K - 0 1"));
}

void testGameEndDetection() {
    Position pos;
    CHECK(pos.setFen("rnb1kbnr/pppp1ppp/8/4p3/6Pq/5P2/PPPPP2P/RNBQKBNR w KQkq - 1 3"));
    CHECK(pos.isCheckmate());
    CHECK(pos.setFen("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1"));
    CHECK(pos.isStalemate());
    CHECK(pos.setFen("4k3/8/8/8/8/8/8/4KB2 w - - 0 1"));
    CHECK(pos.isInsufficientMaterial());
    CHECK(pos.setFen("4k3/8/8/8/8/8/P7/4KB2 w - - 0 1"));
    CHECK(!pos.isInsufficientMaterial());
}

void testRepetition() {
    Position pos;
    pos.setStart();
    for (const char* uci : {"g1f3", "g8f6", "f3g1", "f6g8"}) pos.makeMove(pos.parseUci(uci));
    CHECK(pos.isRepetition());
}

void testSearchFindsMates() {
    Searcher searcher(18);
    Position pos;
    CHECK(pos.setFen("r1bqkb1r/pppp1ppp/2n2n2/4p2Q/2B1P3/8/PPPP1PPP/RNB1K1NR w KQkq - 4 4"));
    SearchResult r = searcher.search(pos, SearchLimits{4, 0, false});
    CHECK_EQ(pos.toUci(r.best), std::string("h5f7"));
    CHECK(isMateScore(r.score));
    CHECK_EQ(mateMovesFromScore(r.score), 1);

    CHECK(pos.setFen("6k1/5ppp/8/8/8/8/5PPP/R5K1 w - - 0 1"));
    CHECK_EQ(shortestMate(pos, 3), 1);
    CHECK(pos.setFen("4r1k1/5ppp/8/8/8/8/5PPP/3R2K1 w - - 0 1"));
    CHECK_EQ(shortestMate(pos, 3), 0);
    CHECK(pos.setFen("6k1/5ppp/8/8/8/8/5PPP/3R2K1 w - - 0 1"));
    CHECK_EQ(shortestMate(pos, 2), 1);
}

void testMateInTwoAndDefence() {
    Position pos;
    CHECK(pos.setFen("1k6/8/1K6/8/8/8/8/6R1 w - - 0 1"));
    CHECK_EQ(shortestMate(pos, 3), 1 + 0);
    CHECK(pos.setFen("k7/8/2K5/8/8/8/8/7R w - - 0 1"));
    int n = shortestMate(pos, 3);
    CHECK(n == 1 || n == 2);

    CHECK(pos.setFen("7k/8/5K2/8/8/8/8/6R1 b - - 0 1"));
    Mv d = bestDefence(pos, 3);
    CHECK(!d.isNull());
}

void testSearchBasics() {
    Searcher searcher(18);
    Position pos;
    CHECK(pos.setFen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"));
    SearchResult r = searcher.search(pos, SearchLimits{5, 0, false});
    CHECK(!r.best.isNull());
    CHECK(std::abs(r.score) < 100);
    CHECK_EQ(r.depth, 5);

    CHECK(pos.setFen("4k3/8/8/8/8/8/4q3/4K2R w K - 0 1"));
    r = searcher.search(pos, SearchLimits{4, 0, false});
    CHECK(!r.best.isNull());
    std::string best = pos.toUci(r.best);
    CHECK(best == "h1e1" || best == "e1e2");

    CHECK(pos.setFen("4k3/8/8/8/8/8/8/R3K2R w KQ - 0 1"));
    CHECK(evaluate(pos) > 800);
    r = searcher.search(pos, SearchLimits{3, 20, false});
    CHECK(r.nodes > 0);
}

void testStopCallback() {
    Searcher searcher(16);
    searcher.setStopCallback([] { return true; });
    Position pos;
    pos.setStart();
    SearchResult r = searcher.search(pos, SearchLimits{12, 0, false});
    CHECK(r.aborted || r.depth < 12);
}

}

int main() {
    testPerft();
    testSlidingAttacks();
    testMakeUnmakeAndKeys();
    testAgreesWithMailboxBoard();
    testFenValidation();
    testGameEndDetection();
    testRepetition();
    testSearchFindsMates();
    testMateInTwoAndDefence();
    testSearchBasics();
    testStopCallback();
    return testing::finish("test_bitboard");
}
