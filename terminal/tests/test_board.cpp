// test_board.cpp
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
#include "board.hpp"
#include "move_utils.hpp"
#include <algorithm>
#include <functional>

using namespace chess;

namespace {

uint64_t perft(Board& board, int depth, bool roundTrip, int roundTripDepth) {
    std::vector<Move> moves = board.generateLegalMoves();
    if (depth == 1) return moves.size();
    uint64_t nodes = 0;
    for (const Move& m : moves) {
        Board saved = board;
        UndoInfo undo;
        board.makeMove(m, undo);
        if (roundTrip && depth > roundTripDepth) {
            Board reloaded;
            std::string error;
            bool ok = reloaded.loadFEN(board.toFEN(), &error);
            if (!ok) {
                std::fprintf(stderr, "FEN round-trip rejected %s: %s\n", board.toFEN().c_str(), error.c_str());
                testing::failures()++;
            } else if (reloaded.toFEN() != board.toFEN() || reloaded.positionKey() != board.positionKey()) {
                std::fprintf(stderr, "FEN round-trip mismatch: %s vs %s\n", board.toFEN().c_str(), reloaded.toFEN().c_str());
                testing::failures()++;
            }
            testing::checks()++;
        }
        nodes += perft(board, depth - 1, roundTrip, roundTripDepth);
        board.unmakeMove(undo);
        if (!(board == saved)) {
            std::fprintf(stderr, "unmakeMove did not restore the board after %s (%s)\n", moveToUci(m).c_str(), saved.toFEN().c_str());
            testing::failures()++;
            board = saved;
        }
        testing::checks()++;
    }
    return nodes;
}

void testPerft(const char* label, const char* fen, int depth, uint64_t expected) {
    Board board;
    std::string error;
    bool loaded = board.loadFEN(fen, &error);
    if (!loaded) std::fprintf(stderr, "%s: loadFEN rejected: %s\n", label, error.c_str());
    CHECK(loaded);
    std::string before = board.toFEN();
    uint64_t nodes = perft(board, depth, true, depth - 2);
    std::printf("perft %-10s d%d = %llu\n", label, depth, static_cast<unsigned long long>(nodes));
    CHECK_EQ(nodes, expected);
    CHECK_EQ(board.toFEN(), before);
}

Move find(const Board& board, const std::string& uci) {
    for (const Move& m : board.generateLegalMoves()) if (moveToUci(m) == uci) return m;
    std::fprintf(stderr, "no legal move %s in %s\n", uci.c_str(), board.toFEN().c_str());
    testing::failures()++;
    return Move{};
}

void play(Board& board, const std::string& uci) {
    Move m = find(board, uci);
    if (m.from == NO_SQUARE) return;
    UndoInfo undo;
    board.makeMove(m, undo);
}

bool hasCastle(const Board& board, bool kingSide) {
    for (const Move& m : board.generateLegalMoves()) {
        if (kingSide ? m.isCastleKingside : m.isCastleQueenside) return true;
    }
    return false;
}

Board fromFen(const std::string& fen) {
    Board b;
    std::string error;
    bool ok = b.loadFEN(fen, &error);
    if (!ok) std::fprintf(stderr, "unexpected FEN rejection (%s): %s\n", fen.c_str(), error.c_str());
    CHECK(ok);
    return b;
}

void testPerftSuite() {
    testPerft("startpos", "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", 4, 197281);
    testPerft("kiwipete", "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 3, 97862);
    testPerft("position3", "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", 4, 43238);
    testPerft("position4", "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", 3, 9467);
    testPerft("position5", "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8", 3, 62379);
}

void testCastlingRightsLost() {
    Board b = fromFen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");
    play(b, "a1a8");
    CHECK_EQ(b.toFEN(), std::string("R3k2r/8/8/8/8/8/8/4K2R b Kk - 0 1"));

    Board c = fromFen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");
    play(c, "e1g1");
    CHECK_EQ(c.toFEN(), std::string("r3k2r/8/8/8/8/8/8/R4RK1 b kq - 1 1"));

    Board d = fromFen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");
    play(d, "h1h8");
    CHECK_EQ(d.toFEN(), std::string("r3k2R/8/8/8/8/8/8/R3K3 b Qq - 0 1"));
}

void testOperatorEqualsDistinguishesCastling() {
    Move normal;
    normal.from = squareFromString("f1");
    normal.to = squareFromString("g1");
    normal.movedPiece = PieceType::KING;
    Move castle = normal;
    castle.isCastleKingside = true;
    CHECK(!(normal == castle));

    Board b = fromFen("4k3/8/8/8/8/8/8/5K1R w K - 0 1");
    int toG1 = 0;
    bool sawNormal = false, sawCastle = false;
    for (const Move& m : b.generateLegalMoves()) {
        if (m.from == normal.from && m.to == normal.to) {
            toG1++;
            if (m.isCastleKingside) sawCastle = true; else sawNormal = true;
        }
    }
    CHECK_EQ(toG1, 2);
    CHECK(sawNormal && sawCastle);
    std::vector<Move> legal = b.generateLegalMoves();
    CHECK(std::count(legal.begin(), legal.end(), normal) == 1);
    CHECK(std::count(legal.begin(), legal.end(), castle) == 1);
}

void testRepetitionKeyEnPassant() {
    Board start;
    play(start, "e2e4");
    std::string afterE4 = start.positionKey();

    Board b;
    play(b, "e2e4");
    play(b, "g8f6");
    play(b, "g1f3");
    play(b, "f6g8");
    play(b, "f3g1");
    CHECK_EQ(b.positionKey(), afterE4);
    CHECK_EQ(b.toFEN().substr(0, b.toFEN().find(' ')), start.toFEN().substr(0, start.toFEN().find(' ')));

    CHECK_EQ(start.toFEN(), std::string("rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1"));

    Board capturable = fromFen("4k3/8/8/8/3p4/8/4P3/4K3 w - - 0 1");
    play(capturable, "e2e4");
    CHECK_EQ(capturable.toFEN(), std::string("4k3/8/8/8/3pP3/8/8/4K3 b - e3 0 1"));
    Board noEp = fromFen("4k3/8/8/8/3pP3/8/8/4K3 b - - 0 1");
    CHECK(capturable.positionKey() != noEp.positionKey());
    CHECK_EQ(capturable.positionKey().substr(64), std::string("b----e3"));

    Board pinned = fromFen("8/8/8/8/R2p3k/8/4P3/4K3 w - - 0 1");
    play(pinned, "e2e4");
    CHECK_EQ(pinned.toFEN(), std::string("8/8/8/8/R2pP2k/8/8/4K3 b - - 0 1"));
    bool epPossible = false;
    for (const Move& m : pinned.generateLegalMoves()) if (m.isEnPassant) epPossible = true;
    CHECK(!epPossible);

    Board wrongSide = fromFen("4k3/8/8/8/3pP3/8/8/4K3 b - e3 0 1");
    bool epLegal = false;
    for (const Move& m : wrongSide.generateLegalMoves()) if (m.isEnPassant) epLegal = true;
    CHECK(epLegal);
}

struct CastleCase {
    const char* label;
    const char* fen;
    bool kingSide;
    const char* after;
};

Move findCastle(const Board& board, bool kingSide) {
    Move found;
    int count = 0;
    for (const Move& m : board.generateLegalMoves()) {
        if (kingSide ? m.isCastleKingside : m.isCastleQueenside) { found = m; count++; }
    }
    CHECK_EQ(count, 1);
    return found;
}

void checkCastleRoundTrip(const CastleCase& c) {
    Board board = fromFen(c.fen);
    Board before = board;
    std::string beforeFen = board.toFEN();
    Move castle = findCastle(board, c.kingSide);
    if (castle.from == NO_SQUARE) {
        std::fprintf(stderr, "no castling move for case: %s\n", c.label);
        testing::failures()++;
        return;
    }
    UndoInfo undo;
    board.makeMove(castle, undo);
    if (board.toFEN() != c.after) {
        std::fprintf(stderr, "case '%s': expected %s got %s\n", c.label, c.after, board.toFEN().c_str());
    }
    CHECK_EQ(board.toFEN(), std::string(c.after));

    Board reloaded = fromFen(board.toFEN());
    CHECK_EQ(reloaded.toFEN(), board.toFEN());

    board.unmakeMove(undo);
    if (board.toFEN() != beforeFen) {
        std::fprintf(stderr, "case '%s': unmake gave %s instead of %s\n", c.label, board.toFEN().c_str(), beforeFen.c_str());
    }
    CHECK_EQ(board.toFEN(), beforeFen);
    CHECK(board == before);
    CHECK_EQ(board.positionKey(), before.positionKey());

    Board again = board;
    UndoInfo undo2;
    again.makeMove(castle, undo2);
    CHECK_EQ(again.toFEN(), std::string(c.after));
    again.unmakeMove(undo2);
    CHECK(again == before);
}

void testStandardCastling() {
    const CastleCase cases[] = {
        {"white O-O",   "r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1", true,  "r3k2r/8/8/8/8/8/8/R4RK1 b kq - 1 1"},
        {"white O-O-O", "r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1", false, "r3k2r/8/8/8/8/8/8/2KR3R b kq - 1 1"},
        {"black O-O",   "r3k2r/8/8/8/8/8/8/R3K2R b KQkq - 0 1", true,  "r4rk1/8/8/8/8/8/8/R3K2R w KQ - 1 2"},
        {"black O-O-O", "r3k2r/8/8/8/8/8/8/R3K2R b KQkq - 0 1", false, "2kr3r/8/8/8/8/8/8/R3K2R w KQ - 1 2"},
        {"white O-O from the start-like position", "rnbqk2r/pppp1ppp/5n2/2b1p3/2B1P3/5N2/PPPP1PPP/RNBQK2R w KQkq - 4 4", true,
         "rnbqk2r/pppp1ppp/5n2/2b1p3/2B1P3/5N2/PPPP1PPP/RNBQ1RK1 b kq - 5 4"},
        {"black O-O-O from a full position", "r3kbnr/pppqpppp/2n5/3p1b2/3P1B2/2N5/PPPQPPPP/R3KBNR b KQkq - 6 5", false,
         "2kr1bnr/pppqpppp/2n5/3p1b2/3P1B2/2N5/PPPQPPPP/R3KBNR w KQ - 7 6"},
    };
    for (const CastleCase& c : cases) checkCastleRoundTrip(c);

    Board start;
    CHECK(!hasCastle(start, true));
    CHECK(!hasCastle(start, false));

    Board blocked = fromFen("4k3/8/8/8/8/8/8/R2QK2R w KQ - 0 1");
    CHECK(hasCastle(blocked, true));
    CHECK(!hasCastle(blocked, false));

    Board attacked = fromFen("4kr2/8/8/8/8/8/8/4K2R w K - 0 1");
    CHECK(!hasCastle(attacked, true));

    Board inCheck = fromFen("4k3/8/8/8/8/8/4r3/R3K2R w KQ - 0 1");
    CHECK(!hasCastle(inCheck, true));
    CHECK(!hasCastle(inCheck, false));

    Board noRights = fromFen("r3k2r/8/8/8/8/8/8/R3K2R w - - 0 1");
    CHECK(!hasCastle(noRights, true));
    CHECK(!hasCastle(noRights, false));
}

void testCustomCastling() {
    const CastleCase cases[] = {
        {"white king b1, rook c1 (queenside)", "4k3/8/8/8/8/8/8/1KR5 w Q - 0 1", false, "4k3/8/8/8/8/8/8/2KR4 b - - 1 1"},
        {"black king b8, rook c8 (queenside)", "1kr5/8/8/8/8/8/8/4K3 b q - 0 1", false, "2kr4/8/8/8/8/8/8/4K3 w - - 1 2"},
        {"white king g1, rook h1 (king already on g1)", "4k3/8/8/8/8/8/8/6KR w K - 0 1", true, "4k3/8/8/8/8/8/8/5RK1 b - - 1 1"},
        {"black king g8, rook h8 (king already on g8)", "6kr/8/8/8/8/8/8/4K3 b k - 0 1", true, "5rk1/8/8/8/8/8/8/4K3 w - - 1 2"},
        {"white rook already on f1", "4k3/8/8/8/8/8/8/4KR2 w K - 0 1", true, "4k3/8/8/8/8/8/8/5RK1 b - - 1 1"},
        {"white rook on g1", "4k3/8/8/8/8/8/8/4K1R1 w K - 0 1", true, "4k3/8/8/8/8/8/8/5RK1 b - - 1 1"},
        {"white king g1 with rook already on f1", "4k3/8/8/8/8/8/8/5RK1 w K - 0 1", true, "4k3/8/8/8/8/8/8/5RK1 b - - 1 1"},
        {"both sides custom, white O-O-O", "1kr3r1/pppppppp/8/8/8/8/PPPPPPPP/1KR3R1 w KQkq - 0 1", false,
         "1kr3r1/pppppppp/8/8/8/8/PPPPPPPP/2KR2R1 b kq - 1 1"},
    };
    for (const CastleCase& c : cases) checkCastleRoundTrip(c);
}

void testCustomCastlingRightsAreNeverTouched() {
    const char* fens[] = {
        "4k3/8/8/8/4K2R/8/8/8 w K - 0 1",
        "4k3/8/8/8/8/8/8/4K3 w KQkq - 0 1",
        "r3k2r/8/8/8/8/8/8/1K6 b KQkq - 0 1",
        "4k3/8/8/8/8/8/8/R3K3 w K - 0 1",
        "1kr5/8/8/8/8/8/8/4K3 b q - 0 1",
    };
    for (const char* fen : fens) {
        Board b = fromFen(fen);
        CHECK_EQ(b.toFEN(), std::string(fen));
    }

    Board editor;
    editor.clear();
    editor.setPiece(squareFromString("b1"), Piece{PieceType::KING, Color::WHITE});
    editor.setPiece(squareFromString("c1"), Piece{PieceType::ROOK, Color::WHITE});
    editor.setPiece(squareFromString("e8"), Piece{PieceType::KING, Color::BLACK});
    editor.setCastleRightWQ(true);
    CHECK(editor.castleRightWQ());
    CHECK(hasCastle(editor, false));
    CHECK_EQ(editor.toFEN(), std::string("4k3/8/8/8/8/8/8/1KR5 w Q - 0 1"));
}

void testCustomCastlingPerftPinned() {
    struct Pinned { const char* fen; int depth; uint64_t nodes; };
    const Pinned positions[] = {
        {"4k3/8/8/8/8/8/8/1KR5 w Q - 0 1", 4, 7066},
        {"1kr5/8/8/8/8/8/8/4K3 b q - 0 1", 4, 7066},
        {"4k3/8/8/8/8/8/8/6KR w K - 0 1", 4, 5571},
        {"6kr/8/8/8/8/8/8/4K3 b k - 0 1", 4, 5571},
        {"4k3/8/8/8/8/8/8/4KR2 w K - 0 1", 4, 4432},
        {"4k3/8/8/8/8/8/8/4K1R1 w K - 0 1", 4, 6539},
        {"4k3/8/8/8/8/8/8/5RK1 w K - 0 1", 4, 5662},
        {"4k3/8/8/8/8/8/8/R3K2R w KQ - 0 1", 4, 17945},
        {"r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1", 3, 13744},
        {"r3k2r/8/8/8/8/8/8/R3K2R b KQkq - 0 1", 3, 13744},
        {"r1k4r/pppppppp/8/8/8/8/PPPPPPPP/R1K4R w KQkq - 0 1", 3, 15156},
        {"1rk3r1/pppppppp/8/8/8/8/PPPPPPPP/1RK3R1 w KQkq - 0 1", 3, 13518},
        {"rk4nr/pppppppp/8/8/8/8/PPPPPPPP/RK4NR w KQkq - 0 1", 3, 8226},
    };
    for (const Pinned& p : positions) testPerft("custom", p.fen, p.depth, p.nodes);
}

void testLoadFenRejectsInvalidCharacters() {
    struct Case { const char* fen; const char* why; };
    const Case bad[] = {
        {"", "empty string"},
        {"zzzz", "fewer than 4 fields"},
        {"9/8/8/8/8/8/8/K6k w - - 0 1", "digit 9"},
        {"0K6/8/8/8/8/8/8/7k w - - 0 1", "digit 0"},
        {"x7/8/8/8/8/8/8/K6k w - - 0 1", "unknown piece letter"},
        {"4k3/8/8/8/8/8/8/4K3Z w - - 0 1", "unknown letter at the end"},
        {"4k3/8/8/8/8/8/8/4K4P w - - 0 1", "rank overflows the board"},
        {"4k3/8/8/8/8/8/8/8/8/4K3 w - - 0 1", "more than 8 ranks"},
    };
    for (const Case& c : bad) {
        Board b;
        std::string error;
        bool accepted = b.loadFEN(c.fen, &error);
        if (accepted) std::fprintf(stderr, "loadFEN accepted (%s): %s\n", c.why, c.fen);
        CHECK(!accepted);
        CHECK(!error.empty());
    }
}

void testLoadFenNeverLeavesPartialState() {
    Board b;
    play(b, "e2e4");
    Board snapshot = b;
    std::string before = b.toFEN();
    uint64_t revisionBefore = b.revision();

    const char* bad[] = {
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNx w KQkq - 0 1",
        "9/8/8/8/8/8/8/K6k w - - 0 1",
        "4k3/8/8/8/8/8/8/4K3 w",
        "zzzz",
        "",
    };
    for (const char* fen : bad) {
        CHECK(!b.loadFEN(fen));
        CHECK_EQ(b.toFEN(), before);
        CHECK(b == snapshot);
        CHECK_EQ(b.revision(), revisionBefore);
    }

    CHECK(b.loadFEN("4k3/8/8/8/8/8/8/R3K2R w KQ - 0 1"));
    CHECK_EQ(b.toFEN(), std::string("4k3/8/8/8/8/8/8/R3K2R w KQ - 0 1"));
    CHECK(b.revision() != revisionBefore);
}

void testRulesRegressions040() {
    Board castle = fromFen("4k3/8/8/8/R3K2R/8/8/8 w KQ - 0 1");
    for (const Move& m : castle.generateLegalMoves()) CHECK(!m.isCastleKingside && !m.isCastleQueenside);
    CHECK(!Board().loadFEN("4k3/8/8/8/8/8/4K3 w - - 0 1"));
    CHECK(fromFen("4k3/8/8/8/8/8/8/4K3 w - - 0 1").isInsufficientMaterial());
    CHECK(!fromFen("4k3/8/8/8/8/8/4P3/4K3 w - - 0 1").isInsufficientMaterial());
    CHECK_EQ(fromFen("4k3/8/8/8/8/8/8/1KR5 w Q - 0 1").toEngineFEN(), std::string("4k3/8/8/8/8/8/8/1KR5 w - - 0 1"));
}

void testLoadFenStaysLenientAboutPositionContent() {
    CHECK(Board().loadFEN("8/8/8/8/8/8/8/8 w - - 0 1"));
    CHECK(Board().loadFEN("4k3/8/8/8/8/8/8/4K3 w KQkq - 0 1"));
    CHECK(Board().loadFEN("4k3/8/8/8/8/8/4R3/4K3 w - - 0 1"));
    CHECK(Board().loadFEN("4k3/8/8/8/8/8/8/4K3 w - e4 0 1"));
    CHECK(!Board().loadFEN("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBN w KQkq - 0 1"));
}

void testLoadFenRejectsSyntaxErrorsInOptionalFields() {
    const char* bad[] = {
        "4k3/8/8/8/8/8/8/4K3 x - - 0 1",
        "4k3/8/8/8/8/8/8/4K3 W - - 0 1",
        "4k3/8/8/8/8/8/8/4K3 w - z9 0 1",
        "4k3/8/8/8/8/8/8/4K3 w - e 0 1",
        "4k3/8/8/8/8/8/8/4K3 w AHah - 0 1",
        "4k3/8/8/8/8/8/8/4K3 w KQx - 0 1",
    };
    for (const char* fen : bad) {
        Board b;
        std::string error;
        CHECK(!b.loadFEN(fen, &error));
        CHECK(!error.empty());
    }
    CHECK(Board().loadFEN("4k3/8/8/8/8/8/8/4K3 b - - 0 1"));
    CHECK(Board().loadFEN("4k3/8/8/8/8/8/8/4K3 w - e3 0 1"));
}

void testFenCountersAreClamped() {
    Board b;
    CHECK(b.loadFEN("4k3/8/8/8/8/8/8/4K3 w - - 2147483647 2147483647"));
    CHECK_EQ(b.halfmoveClock(), MAX_HALFMOVE_CLOCK);
    CHECK_EQ(b.fullmoveNumber(), MAX_FULLMOVE_NUMBER);
    play(b, "e1e2");
    play(b, "e8e7");
    CHECK_EQ(b.halfmoveClock(), MAX_HALFMOVE_CLOCK);
    CHECK_EQ(b.fullmoveNumber(), MAX_FULLMOVE_NUMBER);

    CHECK(b.loadFEN("4k3/8/8/8/8/8/8/4K3 w - - -5 0"));
    CHECK_EQ(b.halfmoveClock(), 0);
    CHECK_EQ(b.fullmoveNumber(), 1);
    CHECK(b.loadFEN("4k3/8/8/8/8/8/8/4K3 w - -"));
    CHECK_EQ(b.halfmoveClock(), 0);
    CHECK_EQ(b.fullmoveNumber(), 1);
}

void testValidationErrorFindsIllegalPositions() {
    struct Case { const char* fen; bool ok; };
    const Case cases[] = {
        {"rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", true},
        {"4k3/8/8/8/8/8/8/4K3 w - - 0 1", true},
        {"8/8/8/8/8/8/8/8 w - - 0 1", false},
        {"4k3/8/8/8/8/8/8/4K2K w - - 0 1", false},
        {"4k3/4K3/8/8/8/8/8/8 w - - 0 1", false},
        {"4kR2/8/8/8/8/8/8/4K3 w - - 0 1", false},
        {"P3k3/8/8/8/8/8/8/4K3 w - - 0 1", false},
        {"4k3/8/8/8/8/8/8/p3K3 w - - 0 1", false},
        {"4k3/8/8/8/8/8/4r3/4K3 w - - 0 1", true},
    };
    for (const Case& c : cases) {
        Board b;
        CHECK(b.loadFEN(c.fen));
        std::string problem = b.validationError();
        if (c.ok != problem.empty()) std::fprintf(stderr, "validationError mismatch: %s -> '%s'\n", c.fen, problem.c_str());
        CHECK_EQ(problem.empty(), c.ok);
    }
}

void testClear() {
    Board b;
    b.clear();
    for (Square sq = 0; sq < 64; sq++) CHECK(b.pieceAt(sq).isEmpty());
    CHECK_EQ(b.toFEN(), std::string("8/8/8/8/8/8/8/8 w - - 0 1"));
}

void testHasLegalMoves() {
    const char* fens[] = {
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
        "7k/5Q2/6K1/8/8/8/8/8 b - - 0 1",
        "R5k1/5ppp/8/8/8/8/8/6K1 b - - 1 1",
                "6k1/5ppp/8/8/8/8/8/R5K1 w - - 0 1",
    };
    for (const char* fen : fens) {
        Board b = fromFen(fen);
        CHECK_EQ(b.hasLegalMoves(), !b.generateLegalMoves().empty());
    }
    CHECK(!fromFen("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1").hasLegalMoves());
    CHECK(!fromFen("R5k1/5ppp/8/8/8/8/8/6K1 b - - 1 1").hasLegalMoves());
}

void testRevisionTracksMutations() {
    Board a;
    uint64_t r0 = a.revision();
    Board copy = a;
    CHECK_EQ(copy.revision(), r0);
    play(a, "e2e4");
    CHECK(a.revision() != r0);
    CHECK_EQ(copy.revision(), r0);
    uint64_t r1 = a.revision();
    a.setPiece(squareFromString("a3"), Piece{PieceType::KNIGHT, Color::WHITE});
    CHECK(a.revision() != r1);
    uint64_t r2 = a.revision();
    a.setCastleRightWK(false);
    CHECK(a.revision() != r2);
}

}

int main() {
    testRulesRegressions040();
    testPerftSuite();
    testStandardCastling();
    testCustomCastling();
    testCustomCastlingRightsAreNeverTouched();
    testCustomCastlingPerftPinned();
    testCastlingRightsLost();
    testOperatorEqualsDistinguishesCastling();
    testRepetitionKeyEnPassant();
    testLoadFenRejectsInvalidCharacters();
    testLoadFenNeverLeavesPartialState();
    testLoadFenStaysLenientAboutPositionContent();
    testLoadFenRejectsSyntaxErrorsInOptionalFields();
    testFenCountersAreClamped();
    testValidationErrorFindsIllegalPositions();
    testClear();
    testHasLegalMoves();
    testRevisionTracksMutations();
    return testing::finish("test_board");
}
