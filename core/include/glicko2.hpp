// glicko2.hpp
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
#include <vector>

namespace chess::glicko2 {

constexpr double DEFAULT_TAU = 0.75;
constexpr double SCALE = 173.7178;
constexpr double PROVISIONAL_DEVIATION = 110.0;
constexpr double MAX_DEVIATION = 500.0;
constexpr double MIN_DEVIATION = 45.0;

struct Rating {
    double rating = 1500.0;
    double deviation = 500.0;
    double volatility = 0.09;

    bool provisional() const { return deviation > PROVISIONAL_DEVIATION; }
};

struct Outcome {
    Rating opponent;
    double score = 0.0;
};

double expectedScore(const Rating& player, const Rating& opponent);
Rating update(const Rating& player, const std::vector<Outcome>& outcomes, double tau = DEFAULT_TAU);
Rating grow(const Rating& player, double ratingPeriods);

}
