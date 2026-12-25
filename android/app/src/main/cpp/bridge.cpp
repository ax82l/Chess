#include <jni.h>
#include "game.hpp"
#include "puzzles.hpp"
#include "logger.hpp"
#include "content_text.hpp"
static Game game;
static Puzzles puzzles;
static const Board& shown() { return puzzles.on ? puzzles.session.board() : game.board; }
static jstring str(JNIEnv* e, const std::string& s) { return e->NewStringUTF(s.c_str()); }
static std::string cpp(JNIEnv* e, jstring s) {
    const char* c = e->GetStringUTFChars(s, nullptr); std::string r(c);
    e->ReleaseStringUTFChars(s, c); return r;
}
#define FN(type, name) extern "C" JNIEXPORT type JNICALL Java_com_ax82l_chess_Core_##name
FN(void, start)(JNIEnv*, jclass, jint m, jint i) { puzzles.on = false; game.start(m, i); }
FN(jstring, loadFen)(JNIEnv* e, jclass, jstring s) {
    Board b; std::string error, fen = cpp(e, s);
    if (b.loadFEN(fen, &error)) { puzzles.on = false; game.start(0, 0, fen); }
    return str(e, error);
}
FN(jstring, pieces)(JNIEnv* e, jclass) {
    std::string s(64, '.');
    for (int i = 0; i < 64; ++i) {
        Piece p = shown().pieceAt(i);
        if (p.isEmpty()) continue;
        char c = pieceToChar(p.type);
        s[i] = p.color == Color::WHITE ? c : static_cast<char>(c + 32);
    }
    return str(e, s);
}
// "12,20," = legal targets; a trailing p marks a promotion
FN(jstring, targets)(JNIEnv* e, jclass, jint from) {
    std::string s = ",";
    if (puzzles.on ? puzzles.session.solverToMove() : game.result() == "*")
        for (const Move& m : shown().generateLegalMoves())
            if (m.from == from) s += std::to_string(m.to) + (m.promotion != PieceType::NONE ? "p," : ",");
    return str(e, s);
}
FN(jboolean, move)(JNIEnv*, jclass, jint f, jint t, jint p) {
    if (!puzzles.on) return game.move(f, t, p);
    for (const Move& m : puzzles.session.legalMoves())
        if (m.from == f && m.to == t && static_cast<int>(m.promotion) == p) {
            auto r = puzzles.session.submit(m, std::chrono::steady_clock::now());
            puzzles.finish();
            return r != pz::SubmitResult::Rejected;
        }
    return false;
}
FN(void, undo)(JNIEnv*, jclass) { if (!puzzles.on) game.undo(); }
FN(jstring, status)(JNIEnv* e, jclass) {
    if (puzzles.on) return str(e, puzzles.status());
    std::string s = game.result();
    if (game.clock.enabled()) {
        auto t = Game::now();
        s += "\n⚪ " + formatClockMs(game.clock.remainingMs(Color::WHITE, t))
           + "   ⚫ " + formatClockMs(game.clock.remainingMs(Color::BLACK, t));
    }
    return str(e, s);
}
FN(jstring, pgn)(JNIEnv* e, jclass) { return str(e, game.pgn()); }
FN(jstring, fen)(JNIEnv* e, jclass) { return str(e, shown().toFEN()); }
FN(void, blackTime)(JNIEnv*, jclass, jint m, jint i) { game.blackMin = m; game.blackInc = i; }
FN(jstring, presets)(JNIEnv* e, jclass) {
    std::string s;
    for (const TimePreset& p : timePresets())
        s += p.category + " " + std::to_string(p.minutes) + "+" + std::to_string(p.incrementSec) + "\n";
    return str(e, s);
}
FN(jstring, text_1lines)(JNIEnv* e, jclass, jboolean help) {
    std::string s;
    for (const auto& line : help ? content::helpLines() : content::aboutLines()) s += line + "\n";
    return str(e, s);
}
FN(jstring, stats)(JNIEnv* e, jclass) {
    const auto& p = puzzles.profile;
    return str(e, "Rating: " + std::to_string(p.shownRating()) + "\nSolved: " + std::to_string(p.solved)
        + "\nFailed: " + std::to_string(p.failed) + "\nStreak: " + std::to_string(p.streak)
        + "\nBest streak: " + std::to_string(p.bestStreak) + "\nPeak: " + std::to_string(p.peak)
        + "\nPuzzles in bank: " + std::to_string(puzzles.bank.size()));
}
FN(void, redo)(JNIEnv*, jclass) { if (!puzzles.on) game.redo(); }
FN(jstring, save)(JNIEnv* e, jclass) { return str(e, game.save()); }
FN(void, load)(JNIEnv* e, jclass, jstring s) { game.load(cpp(e, s)); }
FN(jboolean, text)(JNIEnv* e, jclass, jstring s) { return !puzzles.on && game.text(cpp(e, s)); }
FN(void, rules)(JNIEnv*, jclass, jboolean t, jboolean f) { game.threefold = t; game.fifty = f; }
FN(jstring, themes)(JNIEnv* e, jclass) {
    std::string s;
    for (pz::Theme t : pz::selectableThemes()) s += std::to_string(static_cast<int>(t)) + ":" + pz::themeLabel(t) + "\n";
    return str(e, s);
}
FN(void, setFilter)(JNIEnv*, jclass, jint theme, jint difficulty) {
    if (theme >= -1) puzzles.profile.themeFilter = theme;
    if (difficulty >= 0) puzzles.profile.difficulty = static_cast<pz::DifficultyMode>(difficulty);
    puzzles.save();
}
FN(void, generate)(JNIEnv*, jclass, jboolean on) { puzzles.generate(on); }
FN(void, openPuzzles)(JNIEnv* e, jclass, jstring d, jstring s) { puzzles.open(cpp(e, d), cpp(e, s)); }
FN(jboolean, nextPuzzle)(JNIEnv*, jclass) { return puzzles.next(); }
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
    std::string s = "FEN " + shown().toFEN() + "\nply " + std::to_string(game.history.size())
        + "  result " + game.result()
        + "\npuzzles " + std::to_string(puzzles.bank.size())
        + "  generator " + (puzzles.worker.running() ? "on" : "off")
        + "  games " + std::to_string(puzzles.worker.gamesPlayed())
        + "  new " + std::to_string(puzzles.worker.produced());
    for (const auto& entry : Logger::instance().recent(8))
        s += "\n[" + entry.tag + "] " + entry.text.substr(0, 90);
    return str(e, s);
}
