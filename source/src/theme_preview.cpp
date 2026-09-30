// theme_preview.cpp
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
#include "theme_preview.hpp"
#include "puzzle_gen.hpp"
#include <thread>
#include <mutex>
#include <condition_variable>
#include <optional>

namespace chess {

namespace {

struct ThemePreviewFrame {
    Board before;
    Board after;
    Square moveFrom = NO_SQUARE;
    Square moveTo = NO_SQUARE;
    Square checkedKingSquare = NO_SQUARE;
};

ThemePreviewFrame generateOneThemePreviewFrame() {
    PuzzleGenParams params;
    params.maxOurMoves = 2;
    params.timePerAttempt = std::chrono::milliseconds(20);
    params.maxCandidatePositions = 30;
    params.minPlies = 8;
    params.maxPlies = 45;

    ThemePreviewFrame frame;
    if (auto puzzle = generatePuzzle(params)) {
        Board before = puzzle->position;
        for (size_t i = 0; i + 1 < puzzle->line.size(); i++) {
            UndoInfo u;
            before.makeMove(puzzle->line[i], u);
        }
        Move finalMove = puzzle->line.back();
        Board after = before;
        UndoInfo u2;
        after.makeMove(finalMove, u2);

        frame.before = before;
        frame.after = after;
        frame.moveFrom = finalMove.from;
        frame.moveTo = finalMove.to;
        frame.checkedKingSquare = after.kingSquare(after.sideToMove());
        return frame;
    }

    while (true) {
        auto mate = generateRandomMateIn1();
        if (mate) {
            frame.before = mate->before;
            frame.after = mate->after;
            frame.moveFrom = mate->mateMove.from;
            frame.moveTo = mate->mateMove.to;
            frame.checkedKingSquare = mate->after.kingSquare(mate->after.sideToMove());
            return frame;
        }
    }
}

class ThemePreviewProducer {
public:
    ThemePreviewProducer() {
        worker_ = std::thread([this] { workerLoop(); });
    }
    ~ThemePreviewProducer() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            stop_ = true;
        }
        cv_.notify_all();
        if (worker_.joinable()) worker_.join();
    }

    std::optional<ThemePreviewFrame> tryTakeNext() {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!ready_) return std::nullopt;
        ThemePreviewFrame frame = *ready_;
        ready_.reset();
        cv_.notify_all();
        return frame;
    }

private:
    void workerLoop() {
        while (true) {
            {
                std::unique_lock<std::mutex> lock(mutex_);
                cv_.wait(lock, [this] { return stop_ || !ready_.has_value(); });
                if (stop_) return;
            }
            ThemePreviewFrame frame = generateOneThemePreviewFrame();
            std::lock_guard<std::mutex> lock(mutex_);
            if (stop_) return;
            ready_ = frame;
        }
    }

    std::thread worker_;
    std::mutex mutex_;
    std::condition_variable cv_;
    std::optional<ThemePreviewFrame> ready_;
    bool stop_ = false;
};

}

void tickThemePreview(ThemePreviewState& state) {
    static ThemePreviewProducer producer;
    auto now = std::chrono::steady_clock::now();

    if (state.initialized && state.showingAfter) {
        long elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(now - state.phaseStart).count();
        if (elapsedMs >= ThemePreviewState::kCycleMs) state.initialized = false;
    }

    if (!state.initialized) {
        auto frame = producer.tryTakeNext();
        if (!frame) return;
        state.beforeBoard = frame->before;
        state.afterBoard = frame->after;
        state.moveFrom = frame->moveFrom;
        state.moveTo = frame->moveTo;
        state.checkedKingSquare = frame->checkedKingSquare;
        state.phaseStart = now;
        state.showingAfter = false;
        state.initialized = true;
        return;
    }

    long elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(now - state.phaseStart).count();
    if (!state.showingAfter && elapsedMs >= ThemePreviewState::kRevealAfterMs) {
        state.showingAfter = true;
    }
}

}
