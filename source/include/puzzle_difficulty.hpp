// puzzle_difficulty.hpp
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
#include <cstdint>

namespace chess::puzzle {

struct DifficultyFeatures {
    int solveDepth = 1;
    int solverMoves = 1;
    int legalMoves = 20;
    int pieceCount = 24;
    int gapCp = 300;
    bool firstCapture = false;
    bool firstCheck = false;
    bool quiet = false;
    bool mate = false;
    bool equality = false;
    int breadth = 1;
    uint64_t themes = 0;
};

int estimateRating(const DifficultyFeatures& f);

}
