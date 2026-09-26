// builtin_engine.hpp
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
// A deliberately tiny built-in engine: picks a random legal move.
// Its only real purpose right now is to prove that IChessEngine works end
// to end. Swap in real search (minimax/alpha-beta + evaluation) later
// without touching anything that uses IChessEngine.
#pragma once
#include "engine_interface.hpp"
#include "board.hpp"

namespace chess {

class BuiltinEngine : public IChessEngine {
public:
    std::string name() const override { return "Built-in Random-Move Engine (placeholder)"; }

    void setOption(const std::string& /*name*/, const std::string& /*value*/) override {
        // No tunable options yet — placeholder for Hash/Threads/etc. later.
    }

    void setPosition(const std::string& fen) override {
        board_.loadFEN(fen);
    }

    EngineResult search(const SearchLimits& /*limits*/) override;

private:
    Board board_;
};

} // namespace chess
