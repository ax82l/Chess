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
#include "analysis.hpp"
#include "notation.hpp"
#include "engine_slots.hpp"
#include "move_utils.hpp"
#include "logger.hpp"
#include <chrono>
#include <cstdlib>

namespace chess {

namespace {
    using Clock = std::chrono::steady_clock;

    constexpr int kStopGraceMs = 3000;

    UciEngine* engineForRole(AppContext& ctx, PendingEngineRole role) {
        switch (role) {
            case PendingEngineRole::GameWhite: return ctx.gameEngineWhite.get();
            case PendingEngineRole::GameBlack: return ctx.gameEngineBlack.get();
            case PendingEngineRole::Default:   return ctx.activeEngineSession.get();
            case PendingEngineRole::Analysis:  return ctx.analysisEngineSession.get();
            case PendingEngineRole::None:      break;
        }
        return nullptr;
    }

    void applyFlagFall(AppContext& ctx, Clock::time_point now) {
        Color loser = ctx.clock.turn();
        if (ctx.board.canPossiblyMate(opposite(loser))) {
            ctx.result = (loser == Color::WHITE) ? GameResult::BLACK_WINS : GameResult::WHITE_WINS;
            ctx.resultReason = "time";
        } else {
            ctx.result = GameResult::DRAW;
            ctx.resultReason = "time, insufficient mating material";
        }
        ctx.clock.pause(now);
        LOG_INFO("game", "flag fall: " << (loser == Color::WHITE ? "white" : "black") << " ran out of time");
    }

    EngineSlot slotForGameSide(const AppContext& ctx, bool isWhiteEngine) {
        if (ctx.currentGameMode == GameMode::EvE) return isWhiteEngine ? EngineSlot::EveWhite : EngineSlot::EveBlack;
        return EngineSlot::Pve;
    }

    void finishHint(AppContext& ctx, const PendingSearch& pending, const EngineResult& result, bool alive) {
        if (!alive) {
            if (pending.role == PendingEngineRole::Default) ctx.activeEngineSession.reset();
            ctx.statusMessage = "Engine disconnected while thinking of a hint.";
            return;
        }
        if (ctx.board.toFEN() != pending.fen) {
            ctx.statusMessage = "The position changed - hint discarded.";
            return;
        }
        std::vector<Move> legalMoves = ctx.board.generateLegalMoves();
        auto matched = validateEngineMove(result.bestMoveUci, legalMoves);
        if (!matched) {
            ctx.statusMessage = "Engine suggested an illegal move — ignored.";
            return;
        }
        ctx.hintFrom = matched->from;
        ctx.hintTo = matched->to;
        ctx.hintExpiresAt = Clock::now() + std::chrono::seconds(10);
        ctx.selectedSquare.reset();
        ctx.statusMessage = "Hint: " + squareToString(matched->from) + squareToString(matched->to);
    }
}

void resetRepetitionHistory(AppContext& ctx) {
    ctx.repetitionKeys.clear();
    ctx.repetitionKeys.push_back(ctx.board.positionKey());
}

void refreshGameResult(AppContext& ctx) {
    if (ctx.result != GameResult::ONGOING) return;
    if (!ctx.board.hasLegalMoves()) {
        if (ctx.board.isInCheck(ctx.board.sideToMove())) {
            ctx.result = (ctx.board.sideToMove() == Color::WHITE) ? GameResult::BLACK_WINS : GameResult::WHITE_WINS;
            ctx.resultReason = "checkmate";
        } else {
            ctx.result = GameResult::DRAW;
            ctx.resultReason = "stalemate";
        }
    } else if (ctx.board.isInsufficientMaterial()) {
        ctx.result = GameResult::DRAW;
        ctx.resultReason = "insufficient material";
    } else if (ctx.rules.fiftyMoveRule && ctx.board.halfmoveClock() >= 100) {
        ctx.result = GameResult::DRAW;
        ctx.resultReason = "fifty-move rule";
    } else if (ctx.rules.threefoldRepetition) {
        std::string key = ctx.board.positionKey();
        int occurrences = 0;
        for (const std::string& k : ctx.repetitionKeys) if (k == key) occurrences++;
        if (occurrences >= 3) {
            ctx.result = GameResult::DRAW;
            ctx.resultReason = "threefold repetition";
        }
    }
    if (ctx.result != GameResult::ONGOING) {
        LOG_INFO("game", "game over: " << (ctx.result == GameResult::WHITE_WINS ? "white wins" : ctx.result == GameResult::BLACK_WINS ? "black wins" : "draw")
                         << " (" << ctx.resultReason << ") after " << ctx.history.size() << " plies");
        abandonEngineSearches(ctx);
    }
}

void abandonEngineSearches(AppContext& ctx) {
    for (UciEngine* engine : {ctx.gameEngineWhite.get(), ctx.gameEngineBlack.get()}) {
        if (engine && engine->isSearching()) engine->abandonSearch();
    }
}

void commitMove(AppContext& ctx, const Move& move, const std::vector<Move>& legalMoves) {
    cancelPendingSearch(ctx, "");
    auto now = Clock::now();
    if (ctx.clock.hasFlagged(now)) {
        applyFlagFall(ctx, now);
        abandonEngineSearches(ctx);
        return;
    }
    std::string san = moveToSAN(ctx.board, move, legalMoves);
    Color mover = ctx.board.sideToMove();
    ClockSnapshot clockBefore = ctx.clock.snapshot(now);
    UndoInfo undo;
    ctx.board.makeMove(move, undo);
    ctx.history.push_back(HistoryEntry{move, san, mover, undo, clockBefore});
    ctx.redoStack.clear();
    ctx.repetitionKeys.push_back(ctx.board.positionKey());
    ctx.clock.onMoveMade(mover, now);
    ctx.boardGeneration++;
    LOG_INFO("game", "ply " << ctx.history.size() << ": " << san << " (" << moveToUci(move) << ") by "
                     << (mover == Color::WHITE ? "white" : "black") << ", generation " << ctx.boardGeneration);
    LOG_DEBUG("game", "fen after ply " << ctx.history.size() << ": " << ctx.board.toFEN());
    refreshGameResult(ctx);
}

void undoLastMove(AppContext& ctx) {
    if (ctx.history.empty()) return;
    cancelPendingSearch(ctx, "");
    abandonEngineSearches(ctx);
    HistoryEntry entry = ctx.history.back();
    ctx.history.pop_back();
    ctx.board.unmakeMove(entry.undo);
    ctx.redoStack.push_back(entry);
    if (!ctx.repetitionKeys.empty()) ctx.repetitionKeys.pop_back();
    ctx.result = GameResult::ONGOING;
    ctx.resultReason.clear();
    ctx.selectedSquare.reset();
    ctx.boardGeneration++;
    auto now = Clock::now();
    ctx.clock.restore(entry.clockBefore, ctx.board.sideToMove(), now);
    ctx.clock.resume(now);
    LOG_INFO("game", "undo: took back " << entry.san << ", now " << ctx.history.size() << " plies, generation " << ctx.boardGeneration);
}

void redoLastMove(AppContext& ctx) {
    if (ctx.redoStack.empty()) return;
    cancelPendingSearch(ctx, "");
    abandonEngineSearches(ctx);
    HistoryEntry entry = ctx.redoStack.back();
    ctx.redoStack.pop_back();
    auto now = Clock::now();
    ClockSnapshot clockBefore = ctx.clock.snapshot(now);
    UndoInfo freshUndo;
    ctx.board.makeMove(entry.move, freshUndo);
    ctx.history.push_back(HistoryEntry{entry.move, entry.san, entry.movedBy, freshUndo, clockBefore});
    ctx.repetitionKeys.push_back(ctx.board.positionKey());
    ctx.selectedSquare.reset();
    ctx.clock.onMoveMade(entry.movedBy, now);
    ctx.boardGeneration++;
    LOG_INFO("game", "redo: replayed " << entry.san << ", now " << ctx.history.size() << " plies, generation " << ctx.boardGeneration);
    refreshGameResult(ctx);
}

void undoForPlayer(AppContext& ctx) {
    if (ctx.currentGameMode != GameMode::PvE) { undoLastMove(ctx); return; }
    Color human = ctx.pveHumanIsWhite ? Color::WHITE : Color::BLACK;
    bool humanMoved = false;
    for (const HistoryEntry& entry : ctx.history) if (entry.movedBy == human) humanMoved = true;
    if (!humanMoved) return;
    do undoLastMove(ctx);
    while (!ctx.history.empty() && ctx.board.sideToMove() != human);
}

void redoForPlayer(AppContext& ctx) {
    redoLastMove(ctx);
    if (ctx.currentGameMode != GameMode::PvE) return;
    Color human = ctx.pveHumanIsWhite ? Color::WHITE : Color::BLACK;
    while (!ctx.redoStack.empty() && ctx.board.sideToMove() != human) redoLastMove(ctx);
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
    auto now = Clock::now();
    if (ctx.result != GameResult::ONGOING) {
        ctx.clock.pause(now);
        return;
    }
    if (ctx.clock.hasFlagged(now)) {
        applyFlagFall(ctx, now);
        abandonEngineSearches(ctx);
    }
}

void applyEnginePosition(const AppContext& ctx, UciEngine& engine) {
    std::vector<std::string> moves;
    bool usable = !ctx.gameStartFen.empty();
    for (const HistoryEntry& entry : ctx.history) {
        const Move& m = entry.move;
        bool castle = m.isCastleKingside || m.isCastleQueenside;
        bool standard = !castle || (fileOf(m.from) == 4 && entry.undo.castleRookFrom != NO_SQUARE
                                    && fileOf(entry.undo.castleRookFrom) == (m.isCastleKingside ? 7 : 0));
        if (m.from == m.to || !standard) {
            usable = false;
            break;
        }
        moves.push_back(moveToUci(m));
    }
    Board start;
    if (usable && start.loadFEN(ctx.gameStartFen)) engine.setPositionWithMoves(start.toEngineFEN(), moves);
    else engine.setPosition(ctx.board.toEngineFEN());
}

void pumpEngineTurn(AppContext& ctx) {
    if (ctx.state != AppState::InGame) return;
    if (ctx.result != GameResult::ONGOING) {
        abandonEngineSearches(ctx);
        return;
    }
    if (ctx.currentGameMode == GameMode::PvP) return;

    Color mover = ctx.board.sideToMove();
    bool isWhite = (mover == Color::WHITE);
    UciEngine* engine = isWhite ? ctx.gameEngineWhite.get() : ctx.gameEngineBlack.get();
    bool engineSide = (ctx.currentGameMode == GameMode::EvE)
                      || (mover != (ctx.pveHumanIsWhite ? Color::WHITE : Color::BLACK));

    auto forfeit = [&](const std::string& reason, const std::string& message) {
        abandonEngineSearches(ctx);
        ctx.result = isWhite ? GameResult::BLACK_WINS : GameResult::WHITE_WINS;
        ctx.resultReason = reason;
        ctx.statusMessage = message;
        LOG_WARN("game", "forfeit by " << (isWhite ? "white" : "black") << ": " << reason);
    };

    if (!engine) {
        if (engineSide) forfeit("engine unavailable", "The engine is no longer available - game ended.");
        return;
    }

    if (!engine->isSearching()) {
        if (!engine->alive()) { forfeit("engine disconnected", "Engine disconnected — game ended."); return; }
        applyEnginePosition(ctx, *engine);
        EngineGameSettings settings = loadSlotSettings(slotForGameSide(ctx, isWhite));
        SearchLimits limits;
        limits.depth = settings.depth;
        limits.movetimeMs = settings.thinkTimeMs;
        if (ctx.clock.enabled()) {
            auto now = Clock::now();
            limits.useClock = true;
            limits.whiteTimeMs = ctx.clock.remainingMs(Color::WHITE, now);
            limits.blackTimeMs = ctx.clock.remainingMs(Color::BLACK, now);
            limits.whiteIncMs = ctx.clock.incrementMs(Color::WHITE);
            limits.blackIncMs = ctx.clock.incrementMs(Color::BLACK);
        }
        engine->startSearch(limits);
        ctx.engineSearchGeneration = ctx.boardGeneration;
        LOG_DEBUG("game", "engine turn started for " << (isWhite ? "white" : "black") << ", generation " << ctx.boardGeneration
                          << (limits.useClock ? ", with clock" : ", no clock"));
        return;
    }

    auto polled = engine->pollSearch(30);
    if (!polled) return;
    if (!engine->alive()) { forfeit("engine disconnected", "Engine disconnected — game ended."); return; }
    if (ctx.engineSearchGeneration != ctx.boardGeneration) {
        LOG_INFO("game", "ignored an engine move from an outdated position (search generation " << ctx.engineSearchGeneration
                         << ", board generation " << ctx.boardGeneration << ")");
        return;
    }

    std::vector<Move> legalMoves = ctx.board.generateLegalMoves();
    auto matched = validateEngineMove(polled->bestMoveUci, legalMoves);
    if (!matched) {
        std::string offending = polled->bestMoveUci;
        LOG_ERROR("game", "engine returned an unplayable move: '" << offending << "' in " << ctx.board.toFEN());
        ctx.gameEngineWhite.reset();
        ctx.gameEngineBlack.reset();
        forfeit("illegal engine move", "Engine returned an unplayable move (" + offending + ") — game ended.");
        return;
    }
    commitMove(ctx, *matched, legalMoves);
}

void armPendingSearch(AppContext& ctx, PendingSearchKind kind, PendingEngineRole role, UciEngine& engine,
                      const std::string& fen, const SearchLimits& limits) {
    auto now = Clock::now();
    PendingSearch pending;
    pending.kind = kind;
    pending.role = role;
    pending.serial = engine.searchSerial();
    pending.fen = fen;
    pending.stopAt = now + std::chrono::milliseconds(searchHardTimeoutMs(limits));
    if (kind == PendingSearchKind::Hint && ctx.clock.enabled() && ctx.clock.running()) {
        ctx.clock.pause(now);
        pending.clockPaused = true;
    }
    ctx.pending = pending;
    LOG_INFO("search", (kind == PendingSearchKind::Hint ? "hint" : "eval") << " armed, serial " << pending.serial
                       << ", hard stop in " << searchHardTimeoutMs(limits) << " ms");
}

void cancelPendingSearch(AppContext& ctx, const std::string& message) {
    if (!ctx.pending.active()) return;
    PendingSearch pending = ctx.pending;
    ctx.pending = PendingSearch{};
    LOG_INFO("search", "pending " << (pending.kind == PendingSearchKind::Hint ? "hint" : "eval") << " cancelled, serial " << pending.serial
                       << (message.empty() ? "" : ": ") << message);
    UciEngine* engine = engineForRole(ctx, pending.role);
    if (engine && engine->isSearching() && engine->searchSerial() == pending.serial) engine->abandonSearch();
    if (pending.clockPaused && ctx.state == AppState::InGame && ctx.result == GameResult::ONGOING) {
        ctx.clock.resume(Clock::now());
    }
    if (!message.empty()) ctx.statusMessage = message;
}

void pumpPendingSearch(AppContext& ctx) {
    if (!ctx.pending.active()) return;
    const PendingSearch pending = ctx.pending;
    bool stateOk = (pending.kind == PendingSearchKind::Hint && ctx.state == AppState::InGame)
                   || (pending.kind == PendingSearchKind::Eval && ctx.state == AppState::InAnalysis);
    UciEngine* engine = engineForRole(ctx, pending.role);
    if (!stateOk || !engine || engine->searchSerial() != pending.serial) {
        cancelPendingSearch(ctx, "Search cancelled.");
        return;
    }

    auto result = engine->pollSearch(0);
    if (!result) {
        auto now = Clock::now();
        if (!engine->isSearching()) {
            cancelPendingSearch(ctx, engine->alive() ? "Search cancelled." : "The engine disconnected.");
        } else if (!pending.stopSent && now >= pending.stopAt) {
            LOG_WARN("search", "hard timeout reached, sending stop (serial " << pending.serial << ")");
            engine->stopSearch();
            ctx.pending.stopSent = true;
            ctx.pending.giveUpAt = now + std::chrono::milliseconds(kStopGraceMs);
        } else if (pending.stopSent && now >= pending.giveUpAt) {
            cancelPendingSearch(ctx, "The engine didn't answer in time.");
        }
        return;
    }

    bool alive = engine->alive();
    LOG_INFO("search", "pending " << (pending.kind == PendingSearchKind::Hint ? "hint" : "eval") << " finished, bestmove '"
                       << result->bestMoveUci << "', depth " << result->depthReached << (alive ? "" : ", engine gone"));
    ctx.pending = PendingSearch{};
    if (pending.clockPaused && ctx.state == AppState::InGame && ctx.result == GameResult::ONGOING) {
        ctx.clock.resume(Clock::now());
    }
    if (pending.kind == PendingSearchKind::Hint) finishHint(ctx, pending, *result, alive);
    else finishAnalysisEval(ctx, pending.fen, *engine, *result, alive);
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
    if (!outcome.success) { ctx.statusMessage = outcome.message; return; }
    ctx.currentGameMode = mode;
    LOG_INFO("game", "new " << (mode == GameMode::PvE ? "PvE" : "EvE") << " game, white='" << ctx.eveWhiteEngineId
                     << "' black='" << ctx.eveBlackEngineId << "' pve='" << ctx.pveEngineId << "'");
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
    if (ctx.pending.active()) {
        return {false, "The engine is already thinking - press Esc to cancel."};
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

    PendingEngineRole role = PendingEngineRole::Default;
    if (engine == ctx.gameEngineWhite.get()) role = PendingEngineRole::GameWhite;
    else if (engine == ctx.gameEngineBlack.get()) role = PendingEngineRole::GameBlack;

    if (engine->isSearching()) engine->abandonSearch();
    applyEnginePosition(ctx, *engine);
    SearchLimits limits;
    limits.depth = settings.depth;
    limits.movetimeMs = settings.thinkTimeMs;
    if (limits.depth <= 0 && limits.nodes <= 0 && limits.movetimeMs <= 0) limits.movetimeMs = 5000;
    engine->startSearch(limits);
    if (!engine->isSearching()) {
        if (role == PendingEngineRole::Default && !engine->alive()) ctx.activeEngineSession.reset();
        return {false, "The engine couldn't start thinking."};
    }

    armPendingSearch(ctx, PendingSearchKind::Hint, role, *engine, ctx.board.toFEN(), limits);
    return {true, "Thinking of a hint... press Esc to cancel."};
}

}
