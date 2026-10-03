// glicko2.cpp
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
#include "glicko2.hpp"
#include <algorithm>
#include <cmath>

namespace chess::glicko2 {

namespace {

constexpr double PI = 3.14159265358979323846;

double gFactor(double phi) {
    return 1.0 / std::sqrt(1.0 + 3.0 * phi * phi / (PI * PI));
}

double expected(double mu, double muJ, double phiJ) {
    return 1.0 / (1.0 + std::exp(-gFactor(phiJ) * (mu - muJ)));
}

}

double expectedScore(const Rating& player, const Rating& opponent) {
    double mu = (player.rating - 1500.0) / SCALE;
    double muJ = (opponent.rating - 1500.0) / SCALE;
    double phiJ = opponent.deviation / SCALE;
    return expected(mu, muJ, phiJ);
}

Rating update(const Rating& player, const std::vector<Outcome>& outcomes, double tau) {
    const double mu = (player.rating - 1500.0) / SCALE;
    const double phi = player.deviation / SCALE;
    const double sigma = player.volatility;

    if (outcomes.empty()) {
        Rating r = player;
        double phiStar = std::sqrt(phi * phi + sigma * sigma);
        r.deviation = std::min(MAX_DEVIATION, phiStar * SCALE);
        return r;
    }

    double vInv = 0.0;
    double deltaSum = 0.0;
    for (const Outcome& o : outcomes) {
        double muJ = (o.opponent.rating - 1500.0) / SCALE;
        double phiJ = o.opponent.deviation / SCALE;
        double g = gFactor(phiJ);
        double e = expected(mu, muJ, phiJ);
        vInv += g * g * e * (1.0 - e);
        deltaSum += g * (o.score - e);
    }
    const double v = 1.0 / vInv;
    const double delta = v * deltaSum;

    const double a = std::log(sigma * sigma);
    const double eps = 1e-6;
    auto f = [&](double x) {
        double ex = std::exp(x);
        double num = ex * (delta * delta - phi * phi - v - ex);
        double den = 2.0 * (phi * phi + v + ex) * (phi * phi + v + ex);
        return num / den - (x - a) / (tau * tau);
    };

    double A = a;
    double B;
    if (delta * delta > phi * phi + v) {
        B = std::log(delta * delta - phi * phi - v);
    } else {
        int k = 1;
        while (f(a - k * tau) < 0.0 && k < 100) k++;
        B = a - k * tau;
    }
    double fA = f(A), fB = f(B);
    int guard = 0;
    while (std::fabs(B - A) > eps && guard++ < 200) {
        double C = A + (A - B) * fA / (fB - fA);
        double fC = f(C);
        if (fC * fB <= 0.0) {
            A = B;
            fA = fB;
        } else {
            fA = fA / 2.0;
        }
        B = C;
        fB = fC;
    }
    const double newSigma = std::exp(A / 2.0);

    const double phiStar = std::sqrt(phi * phi + newSigma * newSigma);
    const double newPhi = 1.0 / std::sqrt(1.0 / (phiStar * phiStar) + 1.0 / v);
    const double newMu = mu + newPhi * newPhi * deltaSum;

    Rating r;
    r.rating = SCALE * newMu + 1500.0;
    r.deviation = std::clamp(SCALE * newPhi, MIN_DEVIATION, MAX_DEVIATION);
    r.volatility = newSigma;
    return r;
}

Rating grow(const Rating& player, double ratingPeriods) {
    if (ratingPeriods <= 0.0) return player;
    Rating r = player;
    double phi = player.deviation / SCALE;
    double phiStar = std::sqrt(phi * phi + player.volatility * player.volatility * ratingPeriods);
    r.deviation = std::min(MAX_DEVIATION, phiStar * SCALE);
    return r;
}

}
