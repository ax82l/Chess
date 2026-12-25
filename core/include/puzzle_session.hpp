// puzzle_session.hpp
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
#include <chrono>
#include <optional>
#include <vector>
#include "board.hpp"
#include "move.hpp"
#include "puzzle_types.hpp"

namespace chess::puzzle {

enum class PuzzlePhase { Idle, Starting, Solving, Solved, Revealed };
enum class SubmitResult { Rejected, Correct, Solved, Wrong };

class PuzzleSession {
public:
    using Clock = std::chrono::steady_clock;

    static constexpr int FIRST_MOVE_DELAY_MS = 900;
    static constexpr int REPLY_DELAY_MS = 450;
    static constexpr int REVEAL_STEP_MS = 800;

    bool start(const Puzzle& puzzle, Clock::time_point now);
    void clear();

    bool active() const { return phase_ != PuzzlePhase::Idle; }
    PuzzlePhase phase() const { return phase_; }
    bool finished() const { return phase_ == PuzzlePhase::Solved || phase_ == PuzzlePhase::Revealed; }
    bool waiting() const { return pendingKind_ != Pending::None; }
    bool solverToMove() const { return phase_ == PuzzlePhase::Solving && pendingKind_ == Pending::None; }

    const Puzzle& puzzle() const { return puzzle_; }
    const Board& board() const { return board_; }
    Color solver() const { return solver_; }
    const std::vector<Move>& legalMoves();

    bool tick(Clock::time_point now);
    void flush();

    SubmitResult submit(const Move& move, Clock::time_point now);
    void setLocked(bool locked) { locked_ = locked; }
    bool locked() const { return locked_; }

    bool hint();
    int hintLevel() const { return hintLevel_; }
    std::optional<Square> hintFrom() const;
    std::optional<Square> hintTo() const;
    void reveal(Clock::time_point now);
    void forfeit();

    std::optional<bool> takeOutcome();
    bool failed() const { return failed_; }
    bool assisted() const { return assisted_; }
    bool hasOutcome() const { return outcomeReady_; }

    int solverMovesDone() const { return solverMovesDone_; }
    int solverMovesTotal() const { return puzzle_.solverMoveCount(); }
    int elapsedSeconds(Clock::time_point now) const;

    Square lastFrom() const { return lastFrom_; }
    Square lastTo() const { return lastTo_; }
    std::string expectedUci() const;

private:
    enum class Pending { None, Opponent, Reveal };

    Puzzle puzzle_;
    Board board_;
    Color solver_ = Color::WHITE;
    PuzzlePhase phase_ = PuzzlePhase::Idle;
    Pending pendingKind_ = Pending::None;
    Clock::time_point pendingAt_{};
    Clock::time_point solvingSince_{};
    Clock::time_point finishedAt_{};
    size_t index_ = 0;
    int solverMovesDone_ = 0;
    int hintLevel_ = 0;
    bool failed_ = false;
    bool locked_ = false;
    bool assisted_ = false;
    bool outcomeReady_ = false;
    bool outcomeTaken_ = false;
    bool outcomeValue_ = false;
    Square lastFrom_ = NO_SQUARE;
    Square lastTo_ = NO_SQUARE;
    uint64_t cacheRevision_ = 0;
    bool cacheValid_ = false;
    std::vector<Move> cache_;

    bool applyUci(const std::string& uci);
    void applyMove(const Move& move);
    void finishSolved(Clock::time_point now);
    void setOutcome(bool success);
    bool isCheckmate() const;
};

}
