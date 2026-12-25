#pragma once
#include <map>
#include <sstream>
#include "board.hpp"
#include "notation.hpp"
#include "time_control.hpp"
using namespace chess;
struct Game {
    struct Ply { UndoInfo undo; std::string san; ClockSnapshot clock; };
    Board board; GameClock clock; std::vector<Ply> history;
    std::map<std::string,int> seen; std::string startFen;
    std::vector<Move> redoStack;
    bool threefold = true, fifty = true; int minutes = 0, inc = 0;
    static GameClock::TimePoint now() { return std::chrono::steady_clock::now(); }
    int blackMin = -1, blackInc = 0;
    void start(int minutes, int inc, const std::string& fen = "") {
        if (fen.empty()) board.setStartPosition(); else board.loadFEN(fen);
        this->minutes = minutes; this->inc = inc; startFen = board.toFEN(); history.clear(); redoStack.clear(); seen.clear(); ++seen[board.positionKey()];
        clock.disable();
        if (minutes > 0) {
            TimeControlConfig c; c.timed = true;
            c.white.presetIndex = -1; c.white.customMinutes = minutes; c.white.customIncrementSec = inc;
            if (blackMin > 0) {
                c.sameForBoth = false; c.black.presetIndex = -1;
                c.black.customMinutes = blackMin; c.black.customIncrementSec = blackInc;
            }
            clock.configure(c, board.sideToMove(), now());
        }
    }
    std::string result() {
        Color side = board.sideToMove();
        if (!board.hasLegalMoves())
            return !board.isInCheck(side) ? "1/2-1/2" : side == Color::WHITE ? "0-1" : "1-0";
        if (clock.enabled() && clock.hasFlagged(now())) return side == Color::WHITE ? "0-1" : "1-0";
        if ((fifty && board.halfmoveClock() >= 100) || (threefold && seen[board.positionKey()] >= 3)) return "1/2-1/2";
        return "*";
    }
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
            if (clock.enabled()) {
                clock.onMoveMade(mover, now());
                if (result() != "*") clock.pause(now());
            }
            return true;
        }
        return false;
    }
    void undo() {
        if (history.empty()) return;
        --seen[board.positionKey()];
        redoStack.push_back(history.back().undo.move);
        board.unmakeMove(history.back().undo);
        if (clock.enabled()) { clock.restore(history.back().clock, board.sideToMove(), now()); clock.resume(now()); }
        history.pop_back();
    }
    // minutes inc whiteMs blackMs / start FEN / from to promo ...
    std::string save() {
        ClockSnapshot c = clock.snapshot(now());
        std::string s = std::to_string(minutes) + " " + std::to_string(inc) + " " + std::to_string(c.whiteMs)
            + " " + std::to_string(c.blackMs) + "\n" + startFen + "\n";
        for (const Ply& p : history)
            s += std::to_string(p.undo.move.from) + " " + std::to_string(p.undo.move.to) + " "
               + std::to_string(static_cast<int>(p.undo.move.promotion)) + " ";
        return s;
    }
    void load(const std::string& text) {
        std::istringstream in(text); int m, i, f, t, p; ClockSnapshot c; std::string fen, moves;
        if (!(in >> m >> i >> c.whiteMs >> c.blackMs)) return;
        in.ignore(); std::getline(in, fen); std::getline(in, moves);
        start(0, 0, fen);
        std::istringstream list(moves);
        while (list >> f >> t >> p) move(f, t, p);
        minutes = m; inc = i;
        if (m > 0) {
            TimeControlConfig cfg; cfg.timed = true;
            cfg.white.presetIndex = -1; cfg.white.customMinutes = m; cfg.white.customIncrementSec = i;
            clock.configure(cfg, board.sideToMove(), now()); clock.restore(c, board.sideToMove(), now());
            if (result() == "*") clock.resume(now());
        }
    }
    bool text(const std::string& input) {
        auto legal = board.generateLegalMoves(); annotateCheckFlags(board, legal);
        auto m = parseUserMove(input, legal, board);
        return m && move(m->from, m->to, static_cast<int>(m->promotion));
    }
    void redo() {
        if (redoStack.empty()) return;
        Move m = redoStack.back(); move(m.from, m.to, static_cast<int>(m.promotion));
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
