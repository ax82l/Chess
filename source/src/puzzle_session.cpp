// puzzle_session.cpp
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
#include "puzzle_session.hpp"
#include "move_utils.hpp"

namespace chess::puzzle {

bool PuzzleSession::start(const Puzzle& puzzle, Clock::time_point now) {
    clear();
    if (!puzzle.valid()) return false;
    Board b;
    if (!b.loadFEN(puzzle.fen)) return false;
    puzzle_ = puzzle;
    board_ = b;
    solver_ = opposite(board_.sideToMove());
    phase_ = PuzzlePhase::Starting;
    pendingKind_ = Pending::Opponent;
    pendingAt_ = now + std::chrono::milliseconds(FIRST_MOVE_DELAY_MS);
    index_ = 0;
    return true;
}

void PuzzleSession::clear() {
    puzzle_ = Puzzle{};
    board_ = Board{};
    solver_ = Color::WHITE;
    phase_ = PuzzlePhase::Idle;
    pendingKind_ = Pending::None;
    index_ = 0;
    solverMovesDone_ = 0;
    hintLevel_ = 0;
    failed_ = false;
    locked_ = false;
    assisted_ = false;
    outcomeReady_ = false;
    outcomeTaken_ = false;
    outcomeValue_ = false;
    lastFrom_ = NO_SQUARE;
    lastTo_ = NO_SQUARE;
    cacheValid_ = false;
    cache_.clear();
}

const std::vector<Move>& PuzzleSession::legalMoves() {
    if (!cacheValid_ || cacheRevision_ != board_.revision()) {
        cache_ = board_.generateLegalMoves();
        cacheRevision_ = board_.revision();
        cacheValid_ = true;
    }
    return cache_;
}

bool PuzzleSession::isCheckmate() const {
    return !board_.hasLegalMoves() && board_.isInCheck(board_.sideToMove());
}

void PuzzleSession::applyMove(const Move& move) {
    UndoInfo undo;
    board_.makeMove(move, undo);
    lastFrom_ = move.from;
    lastTo_ = move.to;
    index_++;
}

bool PuzzleSession::applyUci(const std::string& uci) {
    std::vector<Move> legal = board_.generateLegalMoves();
    for (const Move& m : legal) {
        if (moveToUci(m) == uci) {
            applyMove(m);
            return true;
        }
    }
    return false;
}

std::string PuzzleSession::expectedUci() const {
    if (index_ >= puzzle_.moves.size()) return "";
    return puzzle_.moves[index_];
}

void PuzzleSession::setOutcome(bool success) {
    if (outcomeReady_) return;
    outcomeReady_ = true;
    outcomeValue_ = success;
}

void PuzzleSession::finishSolved(Clock::time_point now) {
    phase_ = PuzzlePhase::Solved;
    pendingKind_ = Pending::None;
    finishedAt_ = now;
    setOutcome(!failed_ && !assisted_);
}

bool PuzzleSession::tick(Clock::time_point now) {
    if (pendingKind_ == Pending::None || now < pendingAt_) return false;
    if (pendingKind_ == Pending::Opponent) {
        pendingKind_ = Pending::None;
        if (phase_ == PuzzlePhase::Starting) {
            if (!applyUci(puzzle_.moves[index_])) {
                clear();
                return true;
            }
            phase_ = PuzzlePhase::Solving;
            solvingSince_ = now;
            return true;
        }
        if (index_ < puzzle_.moves.size()) applyUci(puzzle_.moves[index_]);
        if (index_ >= puzzle_.moves.size()) finishSolved(now);
        return true;
    }
    if (index_ >= puzzle_.moves.size() || !applyUci(puzzle_.moves[index_])) {
        pendingKind_ = Pending::None;
        phase_ = PuzzlePhase::Revealed;
        finishedAt_ = now;
        return true;
    }
    if (index_ >= puzzle_.moves.size()) {
        pendingKind_ = Pending::None;
        phase_ = PuzzlePhase::Revealed;
        finishedAt_ = now;
    } else {
        pendingAt_ = now + std::chrono::milliseconds(REVEAL_STEP_MS);
    }
    return true;
}

void PuzzleSession::flush() {
    int guard = 0;
    while (pendingKind_ != Pending::None && guard++ < 64) tick(pendingAt_ + std::chrono::hours(1));
}

SubmitResult PuzzleSession::submit(const Move& move, Clock::time_point now) {
    if (locked_ || !solverToMove()) return SubmitResult::Rejected;
    if (board_.sideToMove() != solver_) return SubmitResult::Rejected;
    if (index_ >= puzzle_.moves.size()) return SubmitResult::Rejected;

    bool isLegal = false;
    for (const Move& m : legalMoves()) {
        if (m.from == move.from && m.to == move.to && m.promotion == move.promotion) {
            isLegal = true;
            break;
        }
    }
    if (!isLegal) return SubmitResult::Rejected;

    std::string played = moveToUci(move);
    bool expected = (played == puzzle_.moves[index_]);

    Board probe = board_;
    UndoInfo undo;
    probe.makeMove(move, undo);
    bool mates = !probe.hasLegalMoves() && probe.isInCheck(probe.sideToMove());

    if (!expected && !mates) {
        failed_ = true;
        hintLevel_ = 0;
        setOutcome(false);
        return SubmitResult::Wrong;
    }

    applyMove(move);
    solverMovesDone_++;
    hintLevel_ = 0;

    if (mates || index_ >= puzzle_.moves.size()) {
        finishSolved(now);
        return SubmitResult::Solved;
    }
    pendingKind_ = Pending::Opponent;
    pendingAt_ = now + std::chrono::milliseconds(REPLY_DELAY_MS);
    return SubmitResult::Correct;
}

bool PuzzleSession::hint() {
    if (locked_ || !solverToMove() || index_ >= puzzle_.moves.size()) return false;
    if (hintLevel_ < 2) hintLevel_++;
    assisted_ = true;
    setOutcome(false);
    return true;
}

std::optional<Square> PuzzleSession::hintFrom() const {
    if (hintLevel_ < 1 || index_ >= puzzle_.moves.size()) return std::nullopt;
    return squareFromString(puzzle_.moves[index_].substr(0, 2));
}

std::optional<Square> PuzzleSession::hintTo() const {
    if (hintLevel_ < 2 || index_ >= puzzle_.moves.size()) return std::nullopt;
    return squareFromString(puzzle_.moves[index_].substr(2, 2));
}

void PuzzleSession::reveal(Clock::time_point now) {
    if (phase_ != PuzzlePhase::Solving || pendingKind_ == Pending::Reveal) return;
    failed_ = true;
    setOutcome(false);
    hintLevel_ = 0;
    pendingKind_ = Pending::Reveal;
    pendingAt_ = now + std::chrono::milliseconds(REPLY_DELAY_MS);
}

void PuzzleSession::forfeit() {
    if (phase_ != PuzzlePhase::Solving) return;
    failed_ = true;
    setOutcome(false);
}

std::optional<bool> PuzzleSession::takeOutcome() {
    if (!outcomeReady_ || outcomeTaken_) return std::nullopt;
    outcomeTaken_ = true;
    return outcomeValue_;
}

int PuzzleSession::elapsedSeconds(Clock::time_point now) const {
    if (phase_ == PuzzlePhase::Idle || phase_ == PuzzlePhase::Starting) return 0;
    Clock::time_point end = finished() ? finishedAt_ : now;
    return static_cast<int>(std::chrono::duration_cast<std::chrono::seconds>(end - solvingSince_).count());
}

}
