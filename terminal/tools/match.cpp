// match.cpp - referees one game between two UCI engines with random settings.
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
#include "board.hpp"
#include "move_utils.hpp"
#include "process_pipe.hpp"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <map>
#include <random>
#include <sstream>

using namespace chess;
using Clock = std::chrono::steady_clock;

static std::mt19937_64 rng{std::random_device{}()};
static int between(int a, int b) { return std::uniform_int_distribution<int>(a, b)(rng); }

// Reads until a line starts with `word`; keeps the last depth, score and nps.
static bool waitFor(ChildProcess& p, const std::string& word, int ms, std::string& line,
                    int* depth = nullptr, int* score = nullptr, long* nps = nullptr) {
    auto end = Clock::now() + std::chrono::milliseconds(ms);
    while (Clock::now() < end) {
        auto got = p.readLine(100);
        if (!got) { if (p.hasExited()) return false; continue; }
        if (got->rfind(word, 0) == 0) { line = *got; return true; }
        std::istringstream in(*got);
        for (std::string t; in >> t;) {
            if (t == "depth" && depth) in >> *depth;
            else if (t == "nps" && nps) in >> *nps;
            else if (t == "cp" && score) in >> *score;
            else if (t == "mate" && score) { int m = 0; in >> m; *score = m > 0 ? 100000 : -100000; }
        }
    }
    return false;
}

// A legal, unfinished position reached by random moves.
static std::string randomFen() {
    for (;;) {
        Board b;
        int plies = between(6, 16), done = 0;
        for (; done < plies; ++done) {
            auto moves = b.generateLegalMoves();
            if (moves.empty()) break;
            UndoInfo u;
            b.makeMove(moves[between(0, static_cast<int>(moves.size()) - 1)], u);
        }
        if (done == plies && b.hasLegalMoves() && !b.isInCheck(b.sideToMove())) return b.toFEN();
    }
}

int main(int argc, char** argv) {
    const std::string path = argc > 1 ? argv[1] : "/usr/games/stockfish";
    const bool custom = between(1, 10) == 1;
    const bool fifty = between(0, 3) != 0, repetition = between(0, 3) != 0, castling = between(0, 3) != 0;
    const int base = between(10, 30), inc = between(1, 3);  // seconds, tenths

    Board board;
    std::string fen = custom ? randomFen() : board.toFEN();
    if (!castling) {
        std::istringstream in(fen);
        std::string a, b, c, rest;
        in >> a >> b >> c;
        std::getline(in, rest);
        fen = a + " " + b + " -" + rest;
    }
    if (!board.loadFEN(fen)) { std::cerr << "bad FEN\n"; return 1; }

    ChildProcess engine[2];
    std::string line;
    std::cout << "fen " << fen << "\ncustom " << custom << "\ntc " << base << " " << inc
              << "\nrules " << fifty << " " << repetition << " " << castling << "\n";
    for (int i = 0; i < 2; ++i) {
        int skill = between(6, 20), hash = 16 << between(0, 3), threads = between(1, 2);
        if (!engine[i].start(path)) { std::cerr << engine[i].lastError() << "\n"; return 1; }
        engine[i].writeLine("uci");
        if (!waitFor(engine[i], "uciok", 10000, line)) { std::cerr << "no uciok\n"; return 1; }
        engine[i].writeLine("setoption name Skill Level value " + std::to_string(skill));
        engine[i].writeLine("setoption name Hash value " + std::to_string(hash));
        engine[i].writeLine("setoption name Threads value " + std::to_string(threads));
        engine[i].writeLine("isready");
        if (!waitFor(engine[i], "readyok", 10000, line)) { std::cerr << "not ready\n"; return 1; }
        std::cout << (i ? "black " : "white ") << skill << " " << hash << " " << threads << "\n";
    }

    long left[2] = {base * 1000L, base * 1000L};
    std::map<std::string, int> seen;
    std::string moves, result;
    for (int ply = 0; result.empty(); ++ply) {
        const Color us = board.sideToMove();
        const int side = us == Color::WHITE ? 0 : 1;
        const std::string winner = side ? "White" : "Black";
        auto legal = board.generateLegalMoves();
        std::istringstream key(board.toFEN());
        std::string a, b, c, d;
        key >> a >> b >> c >> d;
        if (legal.empty()) result = board.isInCheck(us) ? winner + " wins by checkmate" : "Draw by stalemate";
        else if (board.isInsufficientMaterial()) result = "Draw, not enough material";
        else if (repetition && ++seen[a + b + c + d] >= 3) result = "Draw by repetition";
        else if (fifty && board.halfmoveClock() >= 100) result = "Draw by 50-move rule";
        else if (ply >= 160) result = "Draw, 80-move limit";
        if (!result.empty()) break;

        auto& e = engine[side];
        e.writeLine("position fen " + fen + (moves.empty() ? "" : " moves" + moves));
        std::ostringstream go;
        go << "go wtime " << left[0] << " btime " << left[1] << " winc " << inc * 100 << " binc " << inc * 100;
        int depth = 0, score = 0;
        long nps = 0;
        auto start = Clock::now();
        e.writeLine(go.str());
        bool ok = waitFor(e, "bestmove", static_cast<int>(left[side]) + 500, line, &depth, &score, &nps);
        long used = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count();
        left[side] -= used;
        if (!ok && e.hasExited()) { std::cerr << "engine died\n"; return 1; }
        if (!ok || left[side] <= 0) { result = winner + " wins on time"; break; }
        left[side] += inc * 100;

        std::istringstream best(line);
        std::string word, uci;
        best >> word >> uci;
        auto it = std::find_if(legal.begin(), legal.end(), [&](const Move& m) { return moveToUci(m) == uci; });
        if (it == legal.end()) { std::cerr << "illegal move " << uci << "\n"; return 1; }
        UndoInfo undo;
        board.makeMove(*it, undo);
        moves += " " + uci;
        std::cout << "m " << uci << " " << left[0] << " " << left[1] << " " << depth << " "
                  << (side ? -score : score) << " " << nps << "\n";
    }
    for (auto& e : engine) e.writeLine("quit");
    std::cout << "result " << result << "\n";
}
