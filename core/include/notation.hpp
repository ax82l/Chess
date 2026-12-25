// notation.hpp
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
#include <optional>
#include <string>
#include <vector>
#include "board.hpp"
#include "move.hpp"

namespace chess {

std::string moveToSAN(const Board& board, const Move& move, const std::vector<Move>& legalMoves);

std::optional<Move> parseUserMove(const std::string& input, const std::vector<Move>& legalMoves,
                                    const Board& board);

void annotateCheckFlags(const Board& board, std::vector<Move>& legalMoves);

}
