// builtin_engine.cpp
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
#include "builtin_engine.hpp"
#include "notation.hpp"
#include <random>

namespace chess {

EngineResult BuiltinEngine::search(const SearchLimits& /*limits*/) {
    std::vector<Move> legal = board_.generateLegalMoves();
    EngineResult result;
    if (legal.empty()) return result; // no legal moves: checkmate or stalemate

    static std::mt19937 rng(std::random_device{}());
    std::uniform_int_distribution<size_t> dist(0, legal.size() - 1);
    Move chosen = legal[dist(rng)];

    result.bestMoveUci = squareToString(chosen.from) + squareToString(chosen.to);
    if (chosen.promotion != PieceType::NONE) {
        result.bestMoveUci += static_cast<char>(tolower(pieceToChar(chosen.promotion)));
    }
    result.depthReached = 1;
    return result;
}

} // namespace chess
