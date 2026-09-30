// game_actions.cpp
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
#include "game_actions.hpp"
#include "notation.hpp"
#include "engine_slots.hpp"
#include "move_utils.hpp"
#include <chrono>

namespace chess {

void resetRepetitionHistory(AppContext& ctx) {
    ctx.repetitionKeys.clear();
    ctx.repetitionKeys.push_back(ctx.board.positionKey());
}

void commitMove(AppContext& ctx, const Move& move, const std::vector<Move>& legalMoves) {
    auto now = std::chrono::steady_clock::now();
    std::string san = moveToSAN(ctx.board, move, legalMoves);
    Color mover = ctx.board.sideToMove();
    ClockSnapshot clockBefore = ctx.clock.snapshot(now);
    UndoInfo undo;
    ctx.board.makeMove(move, undo);
    ctx.history.push_back(HistoryEntry{move, san, mover, undo, clockBefore});
    ctx.redoStack.clear();
    ctx.repetitionKeys.push_back(ctx.board.positionKey());
    ctx.clock.onMoveMade(mover, now);
}

void undoLastMove(AppContext& ctx) {
    if (ctx.history.empty()) return;
    HistoryEntry entry = ctx.history.back();
    ctx.history.pop_back();
    ctx.board.unmakeMove(entry.undo);
    ctx.redoStack.push_back(entry);
    if (!ctx.repetitionKeys.empty()) ctx.repetitionKeys.pop_back();
    ctx.result = GameResult::ONGOING;
    ctx.resultReason.clear();
    ctx.selectedSquare.reset();
    auto now = std::chrono::steady_clock::now();
    ctx.clock.restore(entry.clockBefore, ctx.board.sideToMove(), now);
    ctx.clock.resume(now);
}

void redoLastMove(AppContext& ctx) {
    if (ctx.redoStack.empty()) return;
    HistoryEntry entry = ctx.redoStack.back();
    ctx.redoStack.pop_back();
    auto now = std::chrono::steady_clock::now();
    ClockSnapshot clockBefore = ctx.clock.snapshot(now);
    UndoInfo freshUndo;
    ctx.board.makeMove(entry.move, freshUndo);
    ctx.history.push_back(HistoryEntry{entry.move, entry.san, entry.movedBy, freshUndo, clockBefore});
    ctx.repetitionKeys.push_back(ctx.board.positionKey());
    ctx.selectedSquare.reset();
    ctx.clock.onMoveMade(entry.movedBy, now);
}

std::string boardLockReason(const AppContext& ctx) {
    if (ctx.state != AppState::InGame || ctx.result != GameResult::ONGOING) return "";
    if (ctx.currentGameMode == GameMode::EvE) {
        return "EvE: both sides are engines - the board is locked.";
    }
    if (ctx.currentGameMode == GameMode::PvE) {
        Color human = ctx.pveHumanIsWhite ? Color::WHITE : Color::BLACK;
        if (ctx.board.sideToMove() != human) return "The engine is thinking - wait for its move.";
    }
    return "";
}

void updateClock(AppContext& ctx) {
    if (ctx.state != AppState::InGame || !ctx.clock.enabled()) return;
    auto now = std::chrono::steady_clock::now();
    if (ctx.result != GameResult::ONGOING) {
        ctx.clock.pause(now);
        return;
    }
    if (ctx.clock.hasFlagged(now)) {
        Color loser = ctx.clock.turn();
        ctx.result = (loser == Color::WHITE) ? GameResult::BLACK_WINS : GameResult::WHITE_WINS;
        ctx.resultReason = "time";
        ctx.clock.pause(now);
    }
}

namespace {
    EngineSlot slotForGameSide(const AppContext& ctx, bool isWhiteEngine) {
        if (ctx.currentGameMode == GameMode::EvE) return isWhiteEngine ? EngineSlot::EveWhite : EngineSlot::EveBlack;
        return EngineSlot::Pve;
    }
}

void pumpEngineTurn(AppContext& ctx) {
    if (ctx.state != AppState::InGame || ctx.result != GameResult::ONGOING) return;
    if (ctx.currentGameMode == GameMode::PvP) return;

    Color mover = ctx.board.sideToMove();
    bool isWhite = (mover == Color::WHITE);
    UciEngine* engine = isWhite ? ctx.gameEngineWhite.get() : ctx.gameEngineBlack.get();
    if (!engine) return;

    auto disconnect = [&](const std::string& reason) {
        ctx.result = (mover == Color::WHITE) ? GameResult::BLACK_WINS : GameResult::WHITE_WINS;
        ctx.resultReason = reason;
        ctx.statusMessage = "Engine disconnected — game ended.";
    };

    if (!engine->isSearching()) {
        if (!engine->alive()) { disconnect("engine disconnected"); return; }
        engine->setPosition(ctx.board.toFEN());
        EngineGameSettings settings = loadSlotSettings(slotForGameSide(ctx, isWhite));
        SearchLimits limits;
        limits.depth = settings.depth;
        limits.movetimeMs = settings.thinkTimeMs;
        if (ctx.clock.enabled()) {
            auto now = std::chrono::steady_clock::now();
            limits.useClock = true;
            limits.whiteTimeMs = ctx.clock.remainingMs(Color::WHITE, now);
            limits.blackTimeMs = ctx.clock.remainingMs(Color::BLACK, now);
            limits.whiteIncMs = ctx.clock.incrementMs(Color::WHITE);
            limits.blackIncMs = ctx.clock.incrementMs(Color::BLACK);
        }
        engine->startSearch(limits);
        return;
    }

    auto polled = engine->pollSearch(30);
    if (!polled) return;
    if (!engine->alive()) { disconnect("engine disconnected"); return; }

    std::vector<Move> legalMoves = ctx.board.generateLegalMoves();
    auto matched = validateEngineMove(polled->bestMoveUci, legalMoves);
    if (!matched) {
        ctx.statusMessage = "Engine returned an unplayable move (" + polled->bestMoveUci + ") — game paused.";
        ctx.gameEngineWhite.reset();
        ctx.gameEngineBlack.reset();
        return;
    }
    commitMove(ctx, *matched, legalMoves);
}

void startEngineGame(AppContext& ctx, CommandRouter& router, GameMode mode) {
    std::string error;
    std::unique_ptr<UciEngine> white, black;

    if (mode == GameMode::PvE) {
        if (ctx.pveEngineId.empty()) { ctx.statusMessage = "Choose an engine first."; return; }
        auto engine = connectEngineById(ctx.engineManager, ctx.pveEngineId, error);
        if (!engine) { ctx.statusMessage = error; return; }
        if (ctx.pveHumanIsWhite) black = std::move(engine); else white = std::move(engine);
    } else if (mode == GameMode::EvE) {
        if (ctx.eveWhiteEngineId.empty() || ctx.eveBlackEngineId.empty()) {
            ctx.statusMessage = "Choose both White's and Black's engines first.";
            return;
        }
        white = connectEngineById(ctx.engineManager, ctx.eveWhiteEngineId, error);
        if (!white) { ctx.statusMessage = error; return; }
        black = connectEngineById(ctx.engineManager, ctx.eveBlackEngineId, error);
        if (!black) { ctx.statusMessage = error; return; }
    } else {
        return;
    }

    CommandOutcome outcome;
    router.tryHandle("/n", ctx, outcome);
    ctx.currentGameMode = mode;
    ctx.gameEngineWhite = std::move(white);
    ctx.gameEngineBlack = std::move(black);
    ctx.whiteAtBottom = (mode == GameMode::EvE) || ctx.pveHumanIsWhite;
    ctx.menu.subScreen = MenuSubScreen::None;
    ctx.statusMessage = outcome.message;
}

bool ensureDefaultEngineSession(AppContext& ctx, std::string& error) {
    if (ctx.activeEngineSession && ctx.activeEngineSession->alive()) return true;
    ctx.activeEngineSession.reset();

    std::string id = ctx.engineManager.defaultEngineId();
    if (id.empty()) {
        error = "No default engine is set. Open Engine Settings (/s) and pick one.";
        return false;
    }
    auto engine = connectEngineById(ctx.engineManager, id, error);
    if (!engine) return false;
    ctx.activeEngineSession = std::move(engine);
    return true;
}

CommandOutcome runHint(AppContext& ctx) {
    if (ctx.currentGameMode == GameMode::EvE) {
        return {false, "Hints aren't available in EvE — there's no one to hint."};
    }
    if (!ctx.rules.hintsEnabled) {
        return {false, "Hints are turned off in Game Rules."};
    }
    if (ctx.result != GameResult::ONGOING) {
        return {false, "The game is already over."};
    }
    if (!boardLockReason(ctx).empty()) {
        return {false, "Hints are only available on your own turn."};
    }

    UciEngine* engine = nullptr;
    EngineGameSettings settings;

    if (ctx.currentGameMode == GameMode::PvE) {
        UciEngine* opponent = ctx.gameEngineWhite ? ctx.gameEngineWhite.get() : ctx.gameEngineBlack.get();
        if (opponent && opponent->alive() && !opponent->isSearching()) {
            engine = opponent;
            settings = loadSlotSettings(EngineSlot::Pve);
        }
    }

    if (!engine) {
        std::string error;
        if (!ensureDefaultEngineSession(ctx, error)) return {false, error};
        engine = ctx.activeEngineSession.get();
        settings = loadSlotSettings(EngineSlot::Default);
    }

    engine->setPosition(ctx.board.toFEN());
    SearchLimits limits;
    limits.depth = settings.depth;
    limits.movetimeMs = settings.thinkTimeMs;
    ctx.clock.pause(std::chrono::steady_clock::now());
    EngineResult result = engine->search(limits);
    ctx.clock.resume(std::chrono::steady_clock::now());

    if (!engine->alive()) {
        if (engine == ctx.activeEngineSession.get()) ctx.activeEngineSession.reset();
        return {false, "Engine disconnected while thinking of a hint."};
    }

    std::vector<Move> legalMoves = ctx.board.generateLegalMoves();
    auto matched = validateEngineMove(result.bestMoveUci, legalMoves);
    if (!matched) {
        return {false, "Engine suggested an illegal move — ignored."};
    }

    ctx.hintFrom = matched->from;
    ctx.hintTo = matched->to;
    ctx.hintExpiresAt = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    ctx.selectedSquare.reset();
    return {true, "Hint: " + squareToString(matched->from) + squareToString(matched->to)};
}

}
