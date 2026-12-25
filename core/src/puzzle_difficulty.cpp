// puzzle_difficulty.cpp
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
#include "puzzle_difficulty.hpp"
#include "puzzle_types.hpp"
#include <algorithm>
#include <cmath>

namespace chess::puzzle {

int estimateRating(const DifficultyFeatures& f) {
    double r = 430.0;
    r += 135.0 * (std::min(f.solveDepth, 12) - 1);
    r += 120.0 * (f.solverMoves - 1);
    r += 28.0 * std::log2(static_cast<double>(std::max(2, f.legalMoves)));
    r += 5.0 * (std::min(f.pieceCount, 32) - 12);

    if (f.mate) r -= 90.0;
    if (f.mate && f.solverMoves == 1) r -= 120.0;
    if (f.firstCapture) r -= 70.0;
    if (f.firstCheck) r -= 55.0;
    if (f.quiet) r += 140.0;
    if (f.equality) r += 130.0;
    if (f.breadth >= 2) r -= 40.0 * (f.breadth - 1);

    if (f.gapCp < 200) r += 90.0;
    else if (f.gapCp >= 800) r -= 70.0;
    else if (f.gapCp >= 500) r -= 30.0;

    auto has = [&](Theme t) { return hasTheme(f.themes, t); };
    if (has(Theme::HangingPiece)) r -= 150.0;
    if (has(Theme::Fork)) r -= 20.0;
    if (has(Theme::Sacrifice)) r += 170.0;
    if (has(Theme::Deflection)) r += 120.0;
    if (has(Theme::TrappedPiece)) r += 90.0;
    if (has(Theme::Intermezzo)) r += 140.0;
    if (has(Theme::Skewer)) r += 40.0;
    if (has(Theme::DiscoveredAttack)) r += 50.0;
    if (has(Theme::CapturingDefender)) r += 50.0;
    if (has(Theme::UnderPromotion)) r += 150.0;
    if (has(Theme::BackRankMate)) r -= 40.0;
    if (has(Theme::SmotheredMate)) r += 60.0;
    if (has(Theme::Endgame) && !has(Theme::Mate)) r += 40.0;

    int rounded = static_cast<int>(std::lround(r));
    return std::clamp(rounded, MIN_PUZZLE_RATING, 2800);
}

}
