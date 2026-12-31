// bridge.cpp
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
#include <jni.h>
#include "game.hpp"
#include "puzzles.hpp"
#include "logger.hpp"
#include "content_text.hpp"
static Game playGame, review;
static Game* game = &playGame;   // the game screen or the analysis screen
static Puzzles puzzles;
static const Board& shown() { return puzzles.on ? puzzles.session.board() : game->board; }
static jstring str(JNIEnv* e, const std::string& s) { return e->NewStringUTF(s.c_str()); }
static std::string cpp(JNIEnv* e, jstring s) {
    const char* c = e->GetStringUTFChars(s, nullptr); std::string r(c);
    e->ReleaseStringUTFChars(s, c); return r;
}
static std::string placement(const Board& board) {
    std::string s(64, '.');
    for (int i = 0; i < 64; ++i) {
        Piece p = board.pieceAt(i);
        if (p.isEmpty()) continue;
        char c = pieceToChar(p.type);
        s[i] = p.color == Color::WHITE ? c : static_cast<char>(c + 32);
    }
    return s;
}
static std::string check(const std::string& fen) {
    Board b; std::string error;
    if (!b.loadFEN(fen, &error)) return error;
    return b.validationError();
}
static int squareOr(std::optional<Square> sq) { return sq ? static_cast<int>(*sq) : -1; }
static Color colorOf(jboolean white) { return white ? Color::WHITE : Color::BLACK; }
#define FN(type, name) extern "C" JNIEXPORT type JNICALL Java_com_ax82l_chess_Core_##name
FN(void, useReview)(JNIEnv*, jclass, jboolean on) { game = on ? &review : &playGame; }
FN(void, start)(JNIEnv* e, jclass, jint m, jint i, jstring fen) { puzzles.leave(); game->start(m, i, cpp(e, fen)); }
FN(jstring, check)(JNIEnv* e, jclass, jstring s) { return str(e, check(cpp(e, s))); }
FN(jstring, loadFen)(JNIEnv* e, jclass, jstring s) {
    std::string fen = cpp(e, s), error = check(fen);
    if (error.empty()) { puzzles.leave(); game->start(0, 0, fen); }
    return str(e, error);
}
FN(jstring, placementOf)(JNIEnv* e, jclass, jstring s) {
    Board b; if (!b.loadFEN(cpp(e, s))) b.setStartPosition();
    return str(e, placement(b));
}
FN(jstring, pieces)(JNIEnv* e, jclass) { return str(e, placement(shown())); }
// flat list of from, to, promotion for every legal move on screen
FN(jintArray, moves)(JNIEnv* e, jclass) {
    std::vector<jint> out;
    bool allowed = puzzles.on ? puzzles.session.solverToMove() : game->result() == "*";
    if (allowed)
        for (const Move& m : shown().generateLegalMoves()) {
            out.push_back(m.from); out.push_back(m.to); out.push_back(static_cast<int>(m.promotion));
        }
    jintArray a = e->NewIntArray(static_cast<jsize>(out.size()));
    if (!out.empty()) e->SetIntArrayRegion(a, 0, static_cast<jsize>(out.size()), out.data());
    return a;
}
// lastFrom, lastTo, checked king, hintFrom, hintTo
FN(jintArray, marks)(JNIEnv* e, jclass) {
    jint v[5] = {-1, -1, -1, -1, -1};
    const Board& b = shown();
    if (puzzles.on) {
        if (puzzles.session.lastFrom() != NO_SQUARE) { v[0] = puzzles.session.lastFrom(); v[1] = puzzles.session.lastTo(); }
        v[3] = squareOr(puzzles.session.hintFrom()); v[4] = squareOr(puzzles.session.hintTo());
    } else if (!game->history.empty()) {
        v[0] = game->history.back().undo.move.from; v[1] = game->history.back().undo.move.to;
    }
    if (b.isInCheck(b.sideToMove())) v[2] = b.kingSquare(b.sideToMove());
    jintArray a = e->NewIntArray(5); e->SetIntArrayRegion(a, 0, 5, v); return a;
}
FN(jlong, revision)(JNIEnv*, jclass) { return static_cast<jlong>(shown().revision()); }
FN(jboolean, whiteToMove)(JNIEnv*, jclass) { return shown().sideToMove() == Color::WHITE; }
FN(jboolean, move)(JNIEnv*, jclass, jint f, jint t, jint p) {
    if (!puzzles.on) return game->move(f, t, p);
    for (const Move& m : puzzles.session.legalMoves())
        if (m.from == f && m.to == t && static_cast<int>(m.promotion) == p) {
            auto r = puzzles.session.submit(m, std::chrono::steady_clock::now());
            puzzles.finish();
            return r != pz::SubmitResult::Rejected;
        }
    return false;
}
FN(void, undo)(JNIEnv*, jclass) { game->undo(); }
FN(void, redo)(JNIEnv*, jclass) { game->redo(); }
FN(void, undoFor)(JNIEnv*, jclass, jboolean white) { game->undoFor(colorOf(white)); }
FN(void, redoFor)(JNIEnv*, jclass, jboolean white) { game->redoFor(colorOf(white)); }
FN(jboolean, canUndo)(JNIEnv*, jclass) { return !game->history.empty(); }
FN(jboolean, canRedo)(JNIEnv*, jclass) { return !game->redoStack.empty(); }
FN(void, resign)(JNIEnv*, jclass, jboolean white) { game->resign(white); }
FN(void, draw)(JNIEnv*, jclass) { game->draw(); }
FN(void, pause)(JNIEnv*, jclass) { playGame.pause(); }
FN(void, resume)(JNIEnv*, jclass) { playGame.resume(); }
FN(jstring, result)(JNIEnv* e, jclass) { return str(e, game->result()); }
FN(jstring, status)(JNIEnv* e, jclass) {
    if (puzzles.on) return str(e, puzzles.status());
    return str(e, game->result());
}
// "" when the game has no clock
FN(jstring, clockOf)(JNIEnv* e, jclass, jboolean white) {
    if (puzzles.on || !game->clock.enabled()) return str(e, "");
    return str(e, formatClockMs(game->clock.remainingMs(colorOf(white), Game::now())));
}
FN(jstring, enginePosition)(JNIEnv* e, jclass) { return str(e, game->enginePosition()); }
FN(jstring, clockArgs)(JNIEnv* e, jclass) { return str(e, game->clockArgs()); }
FN(jstring, pgn)(JNIEnv* e, jclass) { return str(e, game->pgn()); }
FN(jstring, fen)(JNIEnv* e, jclass) { return str(e, shown().toFEN()); }
FN(void, blackTime)(JNIEnv*, jclass, jint m, jint i) { game->blackMin = m; game->blackInc = i; }
FN(jstring, presets)(JNIEnv* e, jclass) {
    std::string s;
    for (const TimePreset& p : timePresets())
        s += p.category + " " + std::to_string(p.minutes) + "+" + std::to_string(p.incrementSec) + "\n";
    return str(e, s);
}
FN(jstring, about)(JNIEnv* e, jclass) {
    std::string s;
    for (const auto& line : content::aboutLines()) s += line + "\n";
    return str(e, s);
}
FN(jstring, stats)(JNIEnv* e, jclass) {
    if (!puzzles.ready) return str(e, "Loading puzzles...");
    const auto& p = puzzles.profile;
    return str(e, "Rating: " + std::to_string(p.shownRating()) + "\nSolved: " + std::to_string(p.solved)
        + "\nFailed: " + std::to_string(p.failed) + "\nStreak: " + std::to_string(p.streak)
        + "\nBest streak: " + std::to_string(p.bestStreak) + "\nPeak: " + std::to_string(p.peak)
        + "\nPuzzles in bank: " + std::to_string(puzzles.bank.size()));
}
FN(jstring, save)(JNIEnv* e, jclass) { return str(e, playGame.save()); }
FN(void, load)(JNIEnv* e, jclass, jstring s) { playGame.load(cpp(e, s)); }
FN(jboolean, text)(JNIEnv* e, jclass, jstring s) { return !puzzles.on && game->text(cpp(e, s)); }
FN(void, rules)(JNIEnv*, jclass, jboolean t, jboolean f) {
    for (Game* g : {&playGame, &review}) { g->threefold = t; g->fifty = f; }
}
FN(jstring, themes)(JNIEnv* e, jclass) {
    std::string s;
    for (pz::Theme t : pz::selectableThemes()) s += std::to_string(static_cast<int>(t)) + ":" + pz::themeLabel(t) + "\n";
    return str(e, s);
}
FN(void, setFilter)(JNIEnv*, jclass, jint theme, jint difficulty) {
    if (!puzzles.ready) return;
    if (theme >= -1) puzzles.profile.themeFilter = theme;
    if (difficulty >= 0) puzzles.profile.difficulty = static_cast<pz::DifficultyMode>(difficulty);
    puzzles.save();
}
FN(void, generate)(JNIEnv*, jclass, jboolean on) { puzzles.generate(on); }
FN(void, openPuzzles)(JNIEnv* e, jclass, jstring d, jstring s) { puzzles.open(cpp(e, d), cpp(e, s)); }
FN(jboolean, puzzlesReady)(JNIEnv*, jclass) { return puzzles.ready.load(); }
FN(jboolean, nextPuzzle)(JNIEnv*, jclass) { return puzzles.next(); }
FN(void, leavePuzzles)(JNIEnv*, jclass) { if (puzzles.on) puzzles.leave(); }
// bit 0 finished, bit 1 locked
FN(jint, puzzleState)(JNIEnv*, jclass) { return (puzzles.session.finished() ? 1 : 0) | (puzzles.session.locked() ? 2 : 0); }
FN(void, hint)(JNIEnv*, jclass) { if (puzzles.on) puzzles.session.hint(); }
FN(void, reveal)(JNIEnv*, jclass) { if (puzzles.on) puzzles.session.reveal(std::chrono::steady_clock::now()); }
FN(jboolean, flipped)(JNIEnv*, jclass) { return puzzles.on && puzzles.session.solver() == Color::BLACK; }
using chess::log::Level;
using chess::log::Logger;
FN(void, devMode)(JNIEnv* e, jclass, jboolean on, jstring path) {
    Logger::instance().configure(on ? Level::Debug : Level::Off, cpp(e, path));
}
FN(void, log)(JNIEnv* e, jclass, jstring tag, jstring text) {
    if (Logger::instance().enabled(Level::Debug)) Logger::instance().write(Level::Debug, cpp(e, tag), cpp(e, text));
}
FN(jstring, devInfo)(JNIEnv* e, jclass) {
    std::string s = "FEN " + shown().toFEN() + "\nply " + std::to_string(game->history.size()) + "  result " + game->result();
    if (puzzles.ready)
        s += "\npuzzles " + std::to_string(puzzles.bank.size())
           + "  generator " + (puzzles.worker.running() ? "on" : "off")
           + "  games " + std::to_string(puzzles.worker.gamesPlayed())
           + "  new " + std::to_string(puzzles.worker.produced());
    for (const auto& entry : Logger::instance().recent(8))
        s += "\n[" + entry.tag + "] " + entry.text.substr(0, 90);
    // engine text can be any bytes, and a cut can split a character: keep NewStringUTF safe
    for (char& c : s) if ((static_cast<unsigned char>(c) >= 0x80) || (c < 0x20 && c != '\n')) c = '?';
    return str(e, s);
}
