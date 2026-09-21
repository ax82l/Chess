// engine_interface.hpp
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
// Every chess engine in this project — the tiny built-in one AND any
// imported UCI engine like Stockfish — implements this same interface.
// That's what lets "engine vs engine" and the analyzer treat all engines
// identically without caring who's actually thinking.
#pragma once
#include <string>
#include <optional>

namespace chess {

// Result of asking an engine to think about a position.
struct EngineResult {
    std::string bestMoveUci;      // e.g. "e2e4" or "e7e8q"
    std::optional<double> scoreCp;   // score in pawns from the side-to-move's view
    std::optional<int> scoreMate;    // moves to mate (positive = engine's side mates), if applicable
    int depthReached = 0;
};

// Search limits — this is where "depth", "movetime", "nodes" etc. live.
// Not every engine needs every field; unused ones are just ignored.
struct SearchLimits {
    int depth = 0;        // 0 = not used
    int movetimeMs = 0;   // 0 = not used
    int64_t nodes = 0;    // 0 = not used
};

class IChessEngine {
public:
    virtual ~IChessEngine() = default;

    // Human-readable name, e.g. "Stockfish 17" or "Built-in Simple Engine".
    virtual std::string name() const = 0;

    // Sets an engine-specific option, e.g. setOption("Hash", "512") or
    // setOption("Threads", "4"). Engines silently ignore options they don't
    // understand, matching real UCI behavior.
    virtual void setOption(const std::string& name, const std::string& value) = 0;

    // Tells the engine which position to think about, given as a FEN string.
    virtual void setPosition(const std::string& fen) = 0;

    // Runs a search under the given limits and returns the result.
    // This call blocks until the engine reports a best move.
    virtual EngineResult search(const SearchLimits& limits) = 0;
};

} // namespace chess
