// puzzle_ui.cpp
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
#include "puzzle_ui.hpp"
#include "game_screen.hpp"
#include "move_utils.hpp"
#include "notation.hpp"
#include <algorithm>
#include <sstream>

namespace chess {

using input::Key;
using input::KeyPress;
using puzzle::PuzzlePhase;
using puzzle::SubmitResult;

namespace {

constexpr int SETUP_ROW_COUNT = 7;

std::string themeFilterLabel(const AppContext& ctx) {
    const puzzle::PuzzleProfile& p = ctx.puzzle.profile;
    if (p.themeFilter < 0) return "Any";
    puzzle::Theme t = static_cast<puzzle::Theme>(p.themeFilter);
    int count = ctx.puzzle.bank.countNear(2000.0, 5000, puzzle::themeBit(t));
    return puzzle::themeLabel(t) + "  (" + std::to_string(count) + " in bank)";
}

void cycleTheme(puzzle::PuzzleProfile& p, int delta) {
    std::vector<puzzle::Theme> themes = puzzle::selectableThemes();
    int count = static_cast<int>(themes.size()) + 1;
    int current = 0;
    if (p.themeFilter >= 0) {
        for (size_t i = 0; i < themes.size(); i++) if (static_cast<int>(themes[i]) == p.themeFilter) current = static_cast<int>(i) + 1;
    }
    current = ((current + delta) % count + count) % count;
    p.themeFilter = current == 0 ? -1 : static_cast<int>(themes[current - 1]);
}

std::string clockText(int seconds) {
    std::ostringstream s;
    s << seconds / 60 << ':' << (seconds % 60 < 10 ? "0" : "") << seconds % 60;
    return s.str();
}

std::string signedDelta(int delta) {
    return (delta >= 0 ? "+" : "") + std::to_string(delta);
}

void enterPuzzleScreen(AppContext& ctx) {
    puzzle::PuzzleApp& app = ctx.puzzle;
    if (ctx.state != AppState::InPuzzle) app.savedWhiteAtBottom = ctx.whiteAtBottom;
    ctx.state = AppState::InPuzzle;
    ctx.menu.subScreen = MenuSubScreen::None;
    ctx.whiteAtBottom = (app.session.solver() == Color::WHITE);
    ctx.cursorSquare = makeSquare(4, app.session.solver() == Color::WHITE ? 1 : 6);
    ctx.selectedSquare.reset();
    ctx.promotion = PromotionPicker{};
    ctx.statusMessage.clear();
    app.actionFocused = false;
    app.actionList.index = 0;
}

void startFromUi(AppContext& ctx) {
    puzzle::PuzzleApp& app = ctx.puzzle;
    if (app.session.active() && !app.session.finished() && app.session.phase() == PuzzlePhase::Solving && !app.session.hasOutcome()
        && !app.session.locked()) {
        app.session.forfeit();
        puzzle::pumpPuzzles(app, puzzle::PuzzleApp::Clock::now(), true);
    }
    if (puzzle::startNextPuzzle(app, puzzle::PuzzleApp::Clock::now())) {
        enterPuzzleScreen(ctx);
    } else {
        ctx.statusMessage = "Generating puzzles for you, one moment...";
    }
}

void applySubmit(AppContext& ctx, SubmitResult result) {
    ctx.selectedSquare.reset();
    switch (result) {
        case SubmitResult::Wrong:
            ctx.statusMessage = "Not the best move. Try again, or use Hint / Solution.";
            break;
        case SubmitResult::Correct:
            ctx.statusMessage = "Correct!";
            break;
        case SubmitResult::Solved:
            ctx.statusMessage = "Puzzle solved!";
            ctx.puzzle.actionFocused = true;
            ctx.puzzle.actionList.index = 0;
            break;
        case SubmitResult::Rejected:
            break;
    }
}

bool executeAction(AppContext& ctx, const std::string& item) {
    puzzle::PuzzleApp& app = ctx.puzzle;
    auto now = puzzle::PuzzleApp::Clock::now();
    if (item == "Hint") {
        if (app.session.hint()) {
            ctx.statusMessage = app.session.hintLevel() >= 2 ? "Hint: the move is highlighted." : "Hint: move the highlighted piece. This puzzle now counts as failed.";
            if (app.session.hintLevel() == 1) ctx.statusMessage = "Hint: move the highlighted piece (this puzzle now counts as failed).";
        }
        app.actionFocused = false;
    } else if (item == "Solution") {
        app.session.reveal(now);
        ctx.statusMessage = "Showing the solution.";
        app.actionFocused = false;
    } else if (item == "Skip" || item == "Next puzzle") {
        startFromUi(ctx);
        if (ctx.state == AppState::InPuzzle) ctx.statusMessage.clear();
    } else if (item == "Exit") {
        if (app.session.active() && !app.session.finished() && app.session.phase() == PuzzlePhase::Solving
            && !app.session.hasOutcome() && !app.session.locked()) {
            app.session.forfeit();
            puzzle::pumpPuzzles(app, puzzle::PuzzleApp::Clock::now(), true);
        }
        leavePuzzleScreen(ctx);
        return true;
    }
    return false;
}

}

bool puzzleContextActive(const AppContext& ctx) {
    if (ctx.state == AppState::InPuzzle) return true;
    return ctx.state == AppState::MainMenu
        && (ctx.menu.subScreen == MenuSubScreen::PuzzleSetup || ctx.menu.subScreen == MenuSubScreen::PuzzleStats);
}

void openPuzzles(AppContext& ctx) {
    puzzle::loadPuzzleData(ctx.puzzle, ctx.engineManager.exeDirectory());
    ctx.menu.subScreen = MenuSubScreen::PuzzleSetup;
    ctx.puzzle.setupList.index = 0;
    puzzle::refreshWorker(ctx.puzzle);
}

void leavePuzzleScreen(AppContext& ctx) {
    puzzle::PuzzleApp& app = ctx.puzzle;
    if (ctx.state == AppState::InPuzzle) ctx.whiteAtBottom = app.savedWhiteAtBottom;
    app.session.clear();
    app.actionFocused = false;
    ctx.state = AppState::MainMenu;
    ctx.menu.subScreen = MenuSubScreen::PuzzleSetup;
    ctx.selectedSquare.reset();
    ctx.promotion = PromotionPicker{};
    puzzle::savePuzzleData(app);
}

void updatePuzzles(AppContext& ctx) {
    puzzle::PuzzleApp& app = ctx.puzzle;
    if (!app.loaded) return;
    std::string before = app.lastPuzzleId;
    bool inContext = puzzleContextActive(ctx);
    if (!inContext) {
        app.awaitingPuzzle = false;
        if (app.session.active()) app.session.clear();
    }
    puzzle::pumpPuzzles(app, puzzle::PuzzleApp::Clock::now(), inContext);
    if (inContext && app.lastPuzzleId != before && app.session.active()) {
        enterPuzzleScreen(ctx);
        ctx.statusMessage.clear();
    }
}

std::vector<std::string> puzzleSetupHeader(const AppContext& ctx) {
    const puzzle::PuzzleApp& app = ctx.puzzle;
    const puzzle::PuzzleProfile& p = app.profile;
    std::vector<std::string> lines;
    lines.push_back("Rating   " + puzzle::ratingText(p.rating));
    std::string solved = "Solved   " + std::to_string(p.solved) + " / " + std::to_string(p.attempts());
    solved += "    Streak " + std::to_string(p.streak) + " (best " + std::to_string(p.bestStreak) + ")";
    lines.push_back(solved);
    lines.push_back(puzzle::workerStatusLine(app));
    if (app.awaitingPuzzle) lines.push_back("Preparing your first puzzles...");
    return lines;
}

std::vector<std::string> puzzleSetupLabels(const AppContext& ctx) {
    const puzzle::PuzzleProfile& p = ctx.puzzle.profile;
    int offset = puzzle::difficultyOffset(p.difficulty);
    std::vector<std::string> labels;
    labels.push_back("Start");
    labels.push_back("Difficulty: " + puzzle::difficultyLabel(p.difficulty) + "  (" + (offset >= 0 ? "+" : "") + std::to_string(offset) + ")");
    labels.push_back("Theme: " + themeFilterLabel(ctx));
    labels.push_back(std::string("Generate in background: ") + (p.backgroundGeneration ? "On" : "Off"));
    labels.push_back("Statistics");
    labels.push_back("Reset rating");
    labels.push_back("Exit");
    return labels;
}

std::vector<std::string> puzzleGeneratorLines(const AppContext& ctx) {
    return puzzle::generatorReport(ctx.puzzle);
}

std::vector<std::string> puzzleStatsPage(const AppContext& ctx) {
    return puzzle::puzzleStatsLines(ctx.puzzle);
}

void confirmResetPuzzles(AppContext& ctx) {
    ctx.confirm.purpose = ConfirmPurpose::ResetPuzzles;
    ctx.confirm.prompt = "Reset your puzzle rating, streak and statistics?";
    ctx.confirm.index = 1;
}

void handlePuzzleSetupKey(AppContext& ctx, const KeyPress& kp) {
    puzzle::PuzzleApp& app = ctx.puzzle;
    if (kp.key == Key::Escape) {
        puzzle::savePuzzleData(app);
        ctx.menu.subScreen = MenuSubScreen::None;
        return;
    }
    if (kp.key == Key::Up) { app.setupList.move(-1, SETUP_ROW_COUNT); return; }
    if (kp.key == Key::Down) { app.setupList.move(1, SETUP_ROW_COUNT); return; }

    int delta = 0;
    if (kp.key == Key::Left) delta = -1;
    else if (kp.key == Key::Right) delta = 1;
    else if (kp.key != Key::Enter) return;
    bool enter = (kp.key == Key::Enter);
    puzzle::PuzzleProfile& p = app.profile;

    switch (app.setupList.index) {
        case 0:
            if (enter) startFromUi(ctx);
            break;
        case 1: {
            if (enter) delta = 1;
            int next = (static_cast<int>(p.difficulty) + delta + puzzle::DIFFICULTY_MODE_COUNT) % puzzle::DIFFICULTY_MODE_COUNT;
            p.difficulty = static_cast<puzzle::DifficultyMode>(next);
            puzzle::savePuzzleData(app);
            break;
        }
        case 2:
            cycleTheme(p, enter ? 1 : delta);
            puzzle::savePuzzleData(app);
            puzzle::refreshWorker(app);
            break;
        case 3:
            p.backgroundGeneration = !p.backgroundGeneration;
            puzzle::savePuzzleData(app);
            puzzle::refreshWorker(app);
            break;
        case 4:
            if (enter) {
                ctx.menu.subScreen = MenuSubScreen::PuzzleStats;
                ctx.menu.textAtExit = false;
                ctx.menu.textScrollTop = 0;
            }
            break;
        case 5:
            if (enter) confirmResetPuzzles(ctx);
            break;
        case 6:
            if (enter) {
                puzzle::savePuzzleData(app);
                ctx.menu.subScreen = MenuSubScreen::None;
            }
            break;
    }
}

void handlePuzzleStatsKey(AppContext& ctx, const KeyPress& kp) {
    int maxScroll = std::max(0, static_cast<int>(puzzleStatsPage(ctx).size()) - TEXT_PAGE_VIEWPORT);
    if (kp.key == Key::Escape) {
        ctx.menu.subScreen = MenuSubScreen::PuzzleSetup;
        return;
    }
    if (ctx.menu.textAtExit) {
        if (kp.key == Key::Down) ctx.menu.textAtExit = false;
        else if (kp.key == Key::Enter) ctx.menu.subScreen = MenuSubScreen::PuzzleSetup;
        return;
    }
    if (kp.key == Key::Up) {
        if (ctx.menu.textScrollTop <= 0) ctx.menu.textAtExit = true;
        else ctx.menu.textScrollTop--;
    } else if (kp.key == Key::Down) {
        ctx.menu.textScrollTop = std::min(ctx.menu.textScrollTop + 1, maxScroll);
    }
}

std::vector<std::string> puzzleActionLabels(const AppContext& ctx) {
    const puzzle::PuzzleSession& s = ctx.puzzle.session;
    std::vector<std::string> labels;
    if (s.finished()) {
        labels.push_back("Next puzzle");
    } else if (s.phase() == PuzzlePhase::Solving) {
        if (!s.locked()) labels.push_back("Hint");
        labels.push_back("Solution");
        labels.push_back(s.locked() ? "Next puzzle" : "Skip");
    }
    labels.push_back("Exit");
    return labels;
}

std::vector<std::string> puzzleInfoLines(const AppContext& ctx) {
    const puzzle::PuzzleApp& app = ctx.puzzle;
    const puzzle::PuzzleSession& s = app.session;
    std::vector<std::string> lines;
    if (!s.active()) return lines;
    auto now = puzzle::PuzzleApp::Clock::now();
    std::string side = s.solver() == Color::WHITE ? "White" : "Black";

    if (s.phase() == PuzzlePhase::Starting) {
        lines.push_back("Get ready... the opponent is about to move.");
        return lines;
    }
    if (s.locked()) {
        lines.push_back("You failed this puzzle before, so it cannot be played again.");
        lines.push_back("Look at the position, open Solution, or go to the next puzzle.");
        lines.push_back("Reset rating in the Puzzles setup unlocks it.");
        return lines;
    }
    if (!s.finished()) {
        lines.push_back("Your move: find the best move for " + side + ".");
        lines.push_back("Move " + std::to_string(std::min(s.solverMovesDone() + 1, s.solverMovesTotal())) + " of "
                        + std::to_string(s.solverMovesTotal()) + "   Time " + clockText(s.elapsedSeconds(now))
                        + "   Rating " + std::to_string(app.profile.shownRating()) + (app.profile.rating.provisional() ? "?" : ""));
        if (s.hintLevel() == 1) {
            auto from = s.hintFrom();
            if (from) lines.push_back("Hint: move the piece on " + squareToString(*from) + ".");
        } else if (s.hintLevel() >= 2) {
            auto from = s.hintFrom();
            auto to = s.hintTo();
            if (from && to) lines.push_back("Hint: " + squareToString(*from) + " to " + squareToString(*to) + ".");
        }
        if (s.failed()) lines.push_back("This puzzle already counts as failed.");
        return lines;
    }

    if (app.priorStatus != puzzle::PriorResult::None) {
        bool wasSolved = app.priorStatus == puzzle::PriorResult::Solved;
        lines.push_back(std::string("Not counted: you already ") + (wasSolved ? "solved" : "failed") + " this puzzle before.");
        lines.push_back("Your rating stays " + std::to_string(app.profile.shownRating()) + "   Puzzle #" + s.puzzle().id);
        return lines;
    }
    bool success = app.lastResult.has_value() ? app.lastResult->success : (!s.failed() && !s.assisted());
    lines.push_back(success ? "Solved!" : (s.phase() == PuzzlePhase::Revealed ? "Solution shown." : "Finished (counted as failed)."));
    if (app.lastResult) {
        const puzzle::AttemptResult& r = *app.lastResult;
        lines.push_back("Your rating  " + std::to_string(r.playerAfter) + "  (" + signedDelta(r.playerAfter - r.playerBefore) + ")"
                        + (app.profile.rating.provisional() ? "  provisional" : ""));
        lines.push_back("Puzzle       " + std::to_string(r.puzzleAfter) + "  (" + signedDelta(r.puzzleAfter - r.puzzleBefore) + ")   #" + s.puzzle().id);
    }
    std::string themes;
    int shown = 0;
    for (puzzle::Theme t : puzzle::themesIn(s.puzzle().themes)) {
        if (t == puzzle::Theme::OneMove || t == puzzle::Theme::Short || t == puzzle::Theme::Long || t == puzzle::Theme::VeryLong) continue;
        if (shown++ >= 5) break;
        if (!themes.empty()) themes += ", ";
        themes += puzzle::themeLabel(t);
    }
    if (!themes.empty()) lines.push_back("Themes: " + themes);
    return lines;
}

void handlePuzzleKey(AppContext& ctx, const KeyPress& kp) {
    puzzle::PuzzleApp& app = ctx.puzzle;
    puzzle::PuzzleSession& session = app.session;
    if (!session.active()) {
        leavePuzzleScreen(ctx);
        return;
    }

    if (app.actionFocused) {
        std::vector<std::string> labels = puzzleActionLabels(ctx);
        int count = static_cast<int>(labels.size());
        app.actionList.index = std::min(app.actionList.index, count - 1);
        if (kp.key == Key::Up) { app.actionList.move(-1, count); return; }
        if (kp.key == Key::Down) { app.actionList.move(1, count); return; }
        if ((kp.key == Key::Left || kp.key == Key::Escape) && !session.finished()) { app.actionFocused = false; return; }
        if (kp.key != Key::Enter) return;
        std::string item = labels[app.actionList.index];
        executeAction(ctx, item);
        return;
    }

    int edgeFile = ctx.whiteAtBottom ? 7 : 0;
    if (kp.key == Key::Right && fileOf(ctx.cursorSquare) == edgeFile) { app.actionFocused = true; return; }
    if (kp.key == Key::Up || kp.key == Key::Down || kp.key == Key::Left || kp.key == Key::Right) {
        ctx.cursorSquare = moveCursor(ctx.cursorSquare, kp.key, ctx.whiteAtBottom);
        return;
    }
    if (kp.key == Key::Escape) {
        if (ctx.selectedSquare.has_value()) ctx.selectedSquare.reset();
        else app.actionFocused = true;
        return;
    }
    if (kp.key != Key::Enter) return;
    if (!session.solverToMove()) return;
    if (session.locked()) {
        ctx.statusMessage = "Failed before. Reset rating to try it again.";
        return;
    }

    const Board& board = session.board();
    if (!ctx.selectedSquare.has_value()) {
        Piece p = board.pieceAt(ctx.cursorSquare);
        if (!p.isEmpty() && p.color == session.solver()) ctx.selectedSquare = ctx.cursorSquare;
        return;
    }
    Square from = *ctx.selectedSquare;
    if (ctx.cursorSquare == from) { ctx.selectedSquare.reset(); return; }

    const std::vector<Move>& legal = session.legalMoves();
    if (openPromotionPickerIfNeeded(ctx, from, ctx.cursorSquare, legal, false)) {
        ctx.promotion.inPuzzle = true;
        return;
    }
    for (const Move& m : legal) {
        if (m.from == from && m.to == ctx.cursorSquare) {
            applySubmit(ctx, session.submit(m, puzzle::PuzzleApp::Clock::now()));
            return;
        }
    }
    Piece other = board.pieceAt(ctx.cursorSquare);
    if (!other.isEmpty() && other.color == session.solver()) ctx.selectedSquare = ctx.cursorSquare;
    else ctx.selectedSquare.reset();
}

void handlePuzzlePromotionKey(AppContext& ctx, const KeyPress& kp) {
    PromotionPicker& pk = ctx.promotion;
    int n = static_cast<int>(pk.options.size());
    if (n == 0) { pk = PromotionPicker{}; return; }
    if (kp.key == Key::Left || kp.key == Key::Up) { pk.index = (pk.index + n - 1) % n; return; }
    if (kp.key == Key::Right || kp.key == Key::Down) { pk.index = (pk.index + 1) % n; return; }

    PieceType picked = PieceType::NONE;
    if (kp.key == Key::Enter) {
        picked = pk.options[pk.index];
    } else if (kp.key == Key::Char) {
        char c = static_cast<char>(std::toupper(static_cast<unsigned char>(kp.ch)));
        for (PieceType t : pk.options) if (pieceToChar(t) == c) picked = t;
    }
    if (picked == PieceType::NONE) return;

    Square from = pk.from, to = pk.to;
    pk = PromotionPicker{};
    const std::vector<Move>& legal = ctx.puzzle.session.legalMoves();
    for (const Move& m : legal) {
        if (m.from == from && m.to == to && m.promotion == picked) {
            applySubmit(ctx, ctx.puzzle.session.submit(m, puzzle::PuzzleApp::Clock::now()));
            return;
        }
    }
    ctx.selectedSquare.reset();
}

std::string submitPuzzleTyped(AppContext& ctx, const std::string& text) {
    puzzle::PuzzleSession& session = ctx.puzzle.session;
    if (session.locked()) return "Failed before. Reset rating to try it again.";
    if (!session.solverToMove()) return session.finished() ? "This puzzle is finished. Choose Next puzzle." : "Wait for the opponent's move.";
    const std::vector<Move>& legal = session.legalMoves();
    auto matched = parseUserMove(text, legal, session.board());
    if (!matched) return "Illegal move";
    applySubmit(ctx, session.submit(*matched, puzzle::PuzzleApp::Clock::now()));
    return ctx.statusMessage;
}

}
