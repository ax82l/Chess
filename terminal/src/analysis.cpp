// analysis.cpp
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
#include "analysis.hpp"
#include "notation.hpp"
#include "game_screen.hpp"
#include "ui_prompts.hpp"
#include "settings_overlay.hpp"
#include "engine_slots.hpp"
#include "game_actions.hpp"
#include <sstream>
#include <iomanip>

namespace chess {

using input::Key;
using input::KeyPress;

void rebuildAnalysisAfterStep(AppContext& ctx) {
    ctx.analysisHintFrom.reset();
    ctx.analysisHintTo.reset();
    ctx.selectedSquare.reset();
    auto cached = ctx.analysisEvalCache.find(ctx.analysisHistory.size());
    ctx.analysisInfoLines = (cached != ctx.analysisEvalCache.end()) ? cached->second : std::vector<std::string>{};
}

void resetAnalysisSession(AppContext& ctx) {
    ctx.analysisEvalCache.clear();
    ctx.analysisRedo.clear();
    ctx.analysisInfoLines.clear();
    ctx.analysisHintFrom.reset();
    ctx.analysisHintTo.reset();
    ctx.selectedSquare.reset();
}

void analysisBack(AppContext& ctx) {
    if (ctx.analysisHistory.empty()) return;
    HistoryEntry entry = ctx.analysisHistory.back();
    ctx.analysisHistory.pop_back();
    ctx.analysisBoard.unmakeMove(entry.undo);
    ctx.analysisRedo.push_back(entry);
    rebuildAnalysisAfterStep(ctx);
}

void analysisForward(AppContext& ctx) {
    if (ctx.analysisRedo.empty()) return;
    HistoryEntry entry = ctx.analysisRedo.back();
    ctx.analysisRedo.pop_back();
    UndoInfo undo;
    ctx.analysisBoard.makeMove(entry.move, undo);
    ctx.analysisHistory.push_back(HistoryEntry{entry.move, entry.san, entry.movedBy, undo, ClockSnapshot{}});
    rebuildAnalysisAfterStep(ctx);
}

void analysisPlayMove(AppContext& ctx, const Move& move, const std::vector<Move>& legalMoves) {
    std::string san = moveToSAN(ctx.analysisBoard, move, legalMoves);
    Color mover = ctx.analysisBoard.sideToMove();
    UndoInfo undo;
    ctx.analysisBoard.makeMove(move, undo);
    ctx.analysisHistory.push_back(HistoryEntry{move, san, mover, undo, ClockSnapshot{}});
    ctx.analysisRedo.clear();
    ctx.selectedSquare.reset();
    for (auto it = ctx.analysisEvalCache.begin(); it != ctx.analysisEvalCache.end();) {
        if (it->first >= ctx.analysisHistory.size()) it = ctx.analysisEvalCache.erase(it);
        else ++it;
    }
    rebuildAnalysisAfterStep(ctx);
}

void loadIntoAnalysis(AppContext& ctx, CommandRouter& router, bool isFen) {
    bool cancelled = false;
    std::string text = ui_prompts::promptLine(ctx, isFen ? "FEN" : "Moves (SAN, e.g. e4 e5 Nf3)", cancelled);
    if (cancelled) return;
    CommandOutcome outcome;
    if (ctx.state != AppState::InAnalysis) router.tryHandle("/a", ctx, outcome);
    resetAnalysisSession(ctx);
    router.tryHandle(std::string(isFen ? "/ifen " : "/isan ") + text, ctx, outcome);
    ctx.statusMessage = outcome.message;
}

void handleAnalysisSetupKey(AppContext& ctx, CommandRouter& router, const KeyPress& kp) {
    if (kp.key == Key::Escape) { ctx.menu.subScreen = MenuSubScreen::None; return; }
    if (kp.key == Key::Up)   { ctx.menu.analysisSetupList.move(-1, 4); return; }
    if (kp.key == Key::Down) { ctx.menu.analysisSetupList.move(1, 4); return; }
    if (kp.key != Key::Enter) return;
    CommandOutcome outcome;
    switch (ctx.menu.analysisSetupList.index) {
        case 0:
            router.tryHandle("/a", ctx, outcome);
            resetAnalysisSession(ctx);
            ctx.statusMessage = outcome.message;
            ctx.menu.subScreen = MenuSubScreen::None;
            break;
        case 1:
        case 2: {
            bool isFen = (ctx.menu.analysisSetupList.index == 1);
            loadIntoAnalysis(ctx, router, isFen);
            if (ctx.state == AppState::InAnalysis) ctx.menu.subScreen = MenuSubScreen::None;
            break;
        }
        case 3: ctx.menu.subScreen = MenuSubScreen::None; break;
    }
}

void handleAnalysisKey(AppContext& ctx, CommandRouter& router, const KeyPress& kp, const std::vector<Move>& legalMoves) {
    if (ctx.analysisMenuFocused) {
        std::vector<std::string> labels = analysisActionLabels(ctx);
        int itemCount = static_cast<int>(labels.size());
        ctx.analysisList.index = std::min(ctx.analysisList.index, itemCount - 1);
        if (kp.key == Key::Up)   { ctx.analysisList.move(-1, itemCount); return; }
        if (kp.key == Key::Down) { ctx.analysisList.move(1, itemCount); return; }
        if (kp.key == Key::Left || kp.key == Key::Escape) { ctx.analysisMenuFocused = false; return; }
        if (kp.key != Key::Enter) return;

        const std::string item = labels[ctx.analysisList.index];
        CommandOutcome outcome;
        if (item == "Back") {
            analysisBack(ctx);
        } else if (item == "Forward") {
            analysisForward(ctx);
        } else if (item == "Evaluate") {
            router.tryHandle("/eval", ctx, outcome);
            ctx.statusMessage = outcome.message;
        } else if (item == "Choose engine") {
            openEnginePicker(ctx, EngineSettingsOverlay::PickTarget::Analysis);
            ctx.analysisMenuFocused = false;
        } else if (item == "Load FEN") {
            loadIntoAnalysis(ctx, router, true);
        } else if (item == "Load SAN") {
            loadIntoAnalysis(ctx, router, false);
        } else if (item == "Exit") {
            router.tryHandle("/exit", ctx, outcome);
            ctx.statusMessage = outcome.message;
            ctx.analysisMenuFocused = false;
        }
        ctx.analysisList.index = std::min(ctx.analysisList.index, static_cast<int>(analysisActionLabels(ctx).size()) - 1);
        return;
    }

    if (kp.key == Key::Right && fileOf(ctx.cursorSquare) == 7) { ctx.analysisMenuFocused = true; return; }
    if (kp.key == Key::Up || kp.key == Key::Down || kp.key == Key::Left || kp.key == Key::Right) {
        ctx.cursorSquare = moveCursor(ctx.cursorSquare, kp.key, ctx.whiteAtBottom);
        return;
    }
    if (kp.key == Key::Escape) { ctx.selectedSquare.reset(); return; }
    if (kp.key != Key::Enter) return;

    if (!ctx.selectedSquare.has_value()) {
        Piece p = ctx.analysisBoard.pieceAt(ctx.cursorSquare);
        if (!p.isEmpty() && p.color == ctx.analysisBoard.sideToMove()) ctx.selectedSquare = ctx.cursorSquare;
        return;
    }

    Square from = *ctx.selectedSquare;
    if (ctx.cursorSquare == from) { ctx.selectedSquare.reset(); return; }

    if (openPromotionPickerIfNeeded(ctx, from, ctx.cursorSquare, legalMoves, true)) return;

    const Move* chosen = nullptr;
    for (const Move& m : legalMoves) {
        if (m.from == from && m.to == ctx.cursorSquare) { chosen = &m; break; }
    }
    if (chosen) {
        analysisPlayMove(ctx, *chosen, legalMoves);
        return;
    }

    Piece other = ctx.analysisBoard.pieceAt(ctx.cursorSquare);
    if (!other.isEmpty() && other.color == ctx.analysisBoard.sideToMove()) ctx.selectedSquare = ctx.cursorSquare;
    else ctx.selectedSquare.reset();
}

CommandOutcome runAnalysisEval(AppContext& ctx) {
    if (ctx.analysisEngineId.empty()) {
        return {false, "Choose an analysis engine first (Analysis menu -> Choose engine)."};
    }
    cancelPendingSearch(ctx, "");
    if (!ctx.analysisEngineSession || !ctx.analysisEngineSession->alive()) {
        std::string error;
        auto engine = connectEngineById(ctx.engineManager, ctx.analysisEngineId, error);
        if (!engine) return {false, error};
        ctx.analysisEngineSession = std::move(engine);
    }

    UciEngine& engine = *ctx.analysisEngineSession;
    if (engine.isSearching()) engine.abandonSearch();

    EngineGameSettings settings = loadSlotSettings(EngineSlot::Analysis);
    std::string fen = ctx.analysisBoard.toFEN();
    engine.setPosition(ctx.analysisBoard.toEngineFEN());
    SearchLimits limits;
    limits.depth = settings.depth;
    limits.movetimeMs = settings.thinkTimeMs;
    if (limits.depth <= 0 && limits.nodes <= 0 && limits.movetimeMs <= 0) limits.movetimeMs = 5000;
    engine.startSearch(limits);
    if (!engine.isSearching()) {
        if (!engine.alive()) ctx.analysisEngineSession.reset();
        return {false, "The engine couldn't start evaluating."};
    }

    armPendingSearch(ctx, PendingSearchKind::Eval, PendingEngineRole::Analysis, engine, fen, limits);
    return {true, "Evaluating... press Esc to cancel."};
}

void finishAnalysisEval(AppContext& ctx, const std::string& fen, UciEngine& engine, const EngineResult& result, bool alive) {
    if (!alive) {
        ctx.analysisEngineSession.reset();
        ctx.statusMessage = "Engine disconnected during evaluation.";
        return;
    }
    if (ctx.analysisBoard.toFEN() != fen) {
        ctx.statusMessage = "The position changed - evaluation discarded.";
        return;
    }

    bool blackToMove = (ctx.analysisBoard.sideToMove() == Color::BLACK);
    std::ostringstream evalText;
    if (result.scoreMate) {
        int m = blackToMove ? -*result.scoreMate : *result.scoreMate;
        evalText << "Eval: mate in " << m;
    } else if (result.scoreCp) {
        double cp = blackToMove ? -*result.scoreCp : *result.scoreCp;
        evalText << "Eval: " << (cp >= 0 ? "+" : "") << std::fixed << std::setprecision(2) << cp;
    } else {
        evalText << "Eval: --";
    }

    std::vector<std::string> lines;
    lines.push_back(engine.name());
    lines.push_back("Depth: " + std::to_string(result.depthReached));
    lines.push_back(evalText.str());

    std::vector<Move> legalMoves = ctx.analysisBoard.generateLegalMoves();
    auto matched = validateEngineMove(result.bestMoveUci, legalMoves);
    if (matched) {
        lines.push_back("Best: " + result.bestMoveUci);
        ctx.analysisHintFrom = matched->from;
        ctx.analysisHintTo = matched->to;
    } else if (!result.bestMoveUci.empty()) {
        lines.push_back("(engine suggested an illegal move — ignored)");
        ctx.analysisHintFrom.reset();
        ctx.analysisHintTo.reset();
    }

    ctx.analysisInfoLines = lines;
    ctx.analysisEvalCache[ctx.analysisHistory.size()] = lines;
    ctx.statusMessage = evalText.str();
}

}
