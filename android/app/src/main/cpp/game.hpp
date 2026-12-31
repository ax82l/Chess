// game.hpp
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
#pragma once
#include <map>
#include <optional>
#include <sstream>
#include "board.hpp"
#include "notation.hpp"
#include "move_utils.hpp"
#include "time_control.hpp"
using namespace chess;

struct Game {
    struct Ply { UndoInfo undo; std::string san; ClockSnapshot clock; };
    Board board; GameClock clock; std::vector<Ply> history;
    std::map<std::string, int> seen; std::string startFen = Board().toFEN();
    std::vector<Move> redoStack;
    std::string over;   // latched result: resignation, agreement, flag, forfeit
    bool threefold = true, fifty = true;
    int minutes = 0, inc = 0, blackMin = -1, blackInc = 0;
    uint64_t cachedRevision = 0; bool cachedHasMoves = true;

    static GameClock::TimePoint now() { return std::chrono::steady_clock::now(); }

    void configureClock() {
        clock.disable();
        if (minutes <= 0) return;
        TimeControlConfig c; c.timed = true;
        c.white.presetIndex = -1; c.white.customMinutes = minutes; c.white.customIncrementSec = inc;
        if (blackMin > 0) {
            c.sameForBoth = false; c.black.presetIndex = -1;
            c.black.customMinutes = blackMin; c.black.customIncrementSec = blackInc;
        }
        clock.configure(c, board.sideToMove(), now());
    }
    void start(int m, int i, const std::string& fen = "") {
        if (fen.empty() || !board.loadFEN(fen)) board.setStartPosition();
        minutes = m; inc = i; startFen = board.toFEN(); over.clear();
        history.clear(); redoStack.clear(); seen.clear(); ++seen[board.positionKey()];
        cachedRevision = 0;
        configureClock();
    }
    bool hasMoves() {
        if (cachedRevision != board.revision()) {
            cachedRevision = board.revision(); cachedHasMoves = board.hasLegalMoves();
        }
        return cachedHasMoves;
    }
    std::string finish(const std::string& r) {
        over = r;
        if (clock.enabled()) clock.pause(now());
        return r;
    }
    std::string result() {
        if (!over.empty()) return over;
        Color side = board.sideToMove();
        const char* loss = side == Color::WHITE ? "0-1" : "1-0";
        if (!hasMoves()) return finish(board.isInCheck(side) ? loss : "1/2-1/2");
        if (clock.enabled() && clock.hasFlagged(now()))
            return finish(board.canPossiblyMate(opposite(side)) ? loss : "1/2-1/2");
        if (board.isInsufficientMaterial() || (fifty && board.halfmoveClock() >= 100)
            || (threefold && seen[board.positionKey()] >= 3)) return finish("1/2-1/2");
        return "*";
    }
    void resign(bool white) { if (result() == "*") finish(white ? "0-1" : "1-0"); }
    void draw() { if (result() == "*") finish("1/2-1/2"); }

    // promo: 0 = none, otherwise the PieceType value
    bool move(int from, int to, int promo) {
        if (result() != "*") return false;
        auto legal = board.generateLegalMoves();
        annotateCheckFlags(board, legal);
        for (const Move& m : legal) {
            if (m.from != from || m.to != to || static_cast<int>(m.promotion) != promo) continue;
            Ply p; p.san = moveToSAN(board, m, legal); p.clock = clock.snapshot(now());
            Color mover = board.sideToMove();
            board.makeMove(m, p.undo);
            if (!redoStack.empty() && redoStack.back() == m) redoStack.pop_back(); else redoStack.clear();
            history.push_back(p); ++seen[board.positionKey()];
            if (clock.enabled()) clock.onMoveMade(mover, now());
            result();
            return true;
        }
        return false;
    }
    void undo() {
        if (history.empty()) return;
        --seen[board.positionKey()];
        redoStack.push_back(history.back().undo.move);
        board.unmakeMove(history.back().undo);
        over.clear();
        if (clock.enabled()) { clock.restore(history.back().clock, board.sideToMove(), now()); clock.resume(now()); }
        history.pop_back();
    }
    void redo() {
        if (redoStack.empty()) return;
        Move m = redoStack.back();
        move(m.from, m.to, static_cast<int>(m.promotion));
    }
    // PvE: step until it is the human's turn again
    void undoFor(Color human) {
        bool moved = false;
        for (const Ply& p : history) if (colorOfPly(p) == human) moved = true;
        if (!moved) return;
        do undo(); while (!history.empty() && board.sideToMove() != human);
    }
    void redoFor(Color human) {
        redo();
        while (!redoStack.empty() && board.sideToMove() != human) redo();
    }
    Color colorOfPly(const Ply& p) const {
        size_t index = static_cast<size_t>(&p - history.data());
        return (history.size() - index) % 2 == 1 ? opposite(board.sideToMove()) : board.sideToMove();
    }
    std::string enginePosition() const {
        Board start;
        bool usable = start.loadFEN(startFen);
        std::string moves;
        for (const Ply& p : history) {
            const Move& m = p.undo.move;
            bool castle = m.isCastleKingside || m.isCastleQueenside;
            if (m.from == m.to || (castle && (fileOf(m.from) != 4 || p.undo.castleRookFrom == NO_SQUARE
                    || fileOf(p.undo.castleRookFrom) != (m.isCastleKingside ? 7 : 0)))) usable = false;
            moves += " " + moveToUci(m);
        }
        if (!usable) return "position fen " + board.toEngineFEN();
        return "position fen " + start.toEngineFEN() + (moves.empty() ? "" : " moves" + moves);
    }
    std::string clockArgs() const {
        if (!clock.enabled()) return "";
        auto t = now();
        return " wtime " + std::to_string(clock.remainingMs(Color::WHITE, t)) + " btime " + std::to_string(clock.remainingMs(Color::BLACK, t))
             + " winc " + std::to_string(clock.incrementMs(Color::WHITE)) + " binc " + std::to_string(clock.incrementMs(Color::BLACK));
    }
    void pause() { if (clock.enabled()) clock.pause(now()); }
    void resume() { if (clock.enabled() && result() == "*") clock.resume(now()); }

    // line 1: v2 min inc blackMin blackInc whiteMs blackMs over; line 2: start FEN; line 3: moves; line 4: redo
    std::string save() {
        ClockSnapshot c = clock.snapshot(now());
        std::ostringstream s;
        s << "v2 " << minutes << ' ' << inc << ' ' << blackMin << ' ' << blackInc << ' ' << c.whiteMs << ' ' << c.blackMs
          << ' ' << (over.empty() ? "*" : over) << '\n' << startFen << '\n';
        for (const Ply& p : history) s << int(p.undo.move.from) << ' ' << int(p.undo.move.to) << ' ' << static_cast<int>(p.undo.move.promotion) << ' ';
        s << '\n';
        for (const Move& m : redoStack) s << int(m.from) << ' ' << int(m.to) << ' ' << static_cast<int>(m.promotion) << ' ';
        return s.str();
    }
    void load(const std::string& text) {
        std::istringstream in(text);
        std::string version, result_, fen, moves, redos;
        int m = 0, i = 0, bm = -1, bi = 0, f, t, p; ClockSnapshot c{};
        if (!(in >> version)) return;
        if (version == "v2") { if (!(in >> m >> i >> bm >> bi >> c.whiteMs >> c.blackMs >> result_)) return; }
        else { m = std::atoi(version.c_str()); if (!(in >> i >> c.whiteMs >> c.blackMs)) return; }
        in.ignore(); std::getline(in, fen); std::getline(in, moves); std::getline(in, redos);
        blackMin = bm; blackInc = bi;
        start(0, 0, fen);
        std::istringstream list(moves);
        while (list >> f >> t >> p) move(f, t, p);
        std::istringstream again(redos);
        while (again >> f >> t >> p) { Move r; r.from = f; r.to = t; r.promotion = static_cast<PieceType>(p); redoStack.push_back(r); }
        minutes = m; inc = i;
        if (!result_.empty() && result_ != "*") over = result_;
        configureClock();
        for (Ply& ply : history) ply.clock = c;   // per-move times are not saved: undo keeps the current ones
        if (clock.enabled()) { clock.restore(c, board.sideToMove(), now()); clock.pause(now()); }
    }
    bool text(const std::string& input) {
        auto legal = board.generateLegalMoves(); annotateCheckFlags(board, legal);
        auto m = parseUserMove(input, legal, board);
        return m && move(m->from, m->to, static_cast<int>(m->promotion));
    }
    std::string pgn() {
        std::string out = "[Result \"" + result() + "\"]\n";
        Board b; b.loadFEN(startFen);
        if (startFen != Board().toFEN()) out += "[SetUp \"1\"]\n[FEN \"" + startFen + "\"]\n";
        out += "\n";
        int n = b.fullmoveNumber(); bool white = b.sideToMove() == Color::WHITE, first = true;
        for (const Ply& p : history) {
            if (white) out += std::to_string(n) + ". ";
            else if (first) out += std::to_string(n) + "... ";
            out += p.san + " ";
            if (!white) ++n;
            white = !white; first = false;
        }
        return out + result();
    }
};
