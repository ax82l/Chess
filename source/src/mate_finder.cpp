// mate_finder.cpp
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
#include "mate_finder.hpp"
#include <algorithm>
#include <array>
#include <cctype>
#include <random>
#include <sstream>

namespace chess {
namespace {

std::mt19937& rng() {
    static std::mt19937 gen(std::random_device{}());
    return gen;
}

int randInt(int lo, int hi) { // inclusive
    std::uniform_int_distribution<int> d(lo, hi);
    return d(rng());
}

using Grid = std::array<Piece, 64>;

std::string gridToFEN(const Grid& g, Color sideToMove) {
    std::ostringstream out;
    for (int rank = 7; rank >= 0; rank--) {
        int emptyRun = 0;
        for (int file = 0; file < 8; file++) {
            Piece p = g[makeSquare(file, rank)];
            if (p.isEmpty()) { emptyRun++; continue; }
            if (emptyRun > 0) { out << emptyRun; emptyRun = 0; }
            char c = pieceToChar(p.type);
            out << static_cast<char>(p.color == Color::WHITE ? std::toupper(c) : std::tolower(c));
        }
        if (emptyRun > 0) out << emptyRun;
        if (rank > 0) out << "/";
    }
    out << " " << (sideToMove == Color::WHITE ? "w" : "b") << " - - 0 1";
    return out.str();
}

// Every empty square the given piece type could have come from to land on
// `dest` in one normal move, given the current occupancy (for sliding
// pieces, only origins with a clear path count). Doesn't know about checks
// or pins — that's left to Board::generateLegalMoves() to filter for real.
std::vector<Square> candidateOrigins(PieceType type, Square dest, const Grid& occ) {
    std::vector<Square> result;
    int df = fileOf(dest), dr = rankOf(dest);

    if (type == PieceType::KNIGHT) {
        static const int deltas[8][2] = {{1,2},{2,1},{-1,2},{-2,1},{1,-2},{2,-1},{-1,-2},{-2,-1}};
        for (auto& d : deltas) {
            int f = df + d[0], r = dr + d[1];
            if (onBoard(f, r) && occ[makeSquare(f, r)].isEmpty()) result.push_back(makeSquare(f, r));
        }
        return result;
    }

    auto pathClear = [&](int fFrom, int rFrom) {
        int stepF = (df > fFrom) - (df < fFrom);
        int stepR = (dr > rFrom) - (dr < rFrom);
        int f = fFrom + stepF, r = rFrom + stepR;
        while (f != df || r != dr) {
            if (!occ[makeSquare(f, r)].isEmpty()) return false;
            f += stepF; r += stepR;
        }
        return true;
    };

    bool rookLike = (type == PieceType::ROOK || type == PieceType::QUEEN);
    bool bishopLike = (type == PieceType::BISHOP || type == PieceType::QUEEN);
    for (int f = 0; f < 8; f++) {
        for (int r = 0; r < 8; r++) {
            if (f == df && r == dr) continue;
            if (!occ[makeSquare(f, r)].isEmpty()) continue;
            bool sameLine = (rookLike && (f == df || r == dr));
            bool sameDiag = (bishopLike && std::abs(f - df) == std::abs(r - dr));
            if ((sameLine || sameDiag) && pathClear(f, r)) result.push_back(makeSquare(f, r));
        }
    }
    return result;
}

} // namespace

std::optional<MateIn1> generateRandomMateIn1(int maxAttempts) {
    static const PieceType kAttackerTypes[] = {
        PieceType::QUEEN, PieceType::ROOK, PieceType::BISHOP, PieceType::KNIGHT
    };

    for (int attempt = 0; attempt < maxAttempts; attempt++) {
        Color loser = (randInt(0, 1) == 0) ? Color::WHITE : Color::BLACK;
        Color winner = opposite(loser);

        // Loser king biased toward an edge, so it's already half-cornered.
        int lf, lr;
        switch (randInt(0, 3)) {
            case 0: lf = 0; lr = randInt(0, 7); break;
            case 1: lf = 7; lr = randInt(0, 7); break;
            case 2: lf = randInt(0, 7); lr = 0; break;
            default: lf = randInt(0, 7); lr = 7; break;
        }
        Square loserKingSq = makeSquare(lf, lr);

        // Winner king anywhere at least 2 squares away (kings can never be
        // adjacent).
        Square winnerKingSq = NO_SQUARE;
        for (int tries = 0; tries < 200; tries++) {
            Square candidate = makeSquare(randInt(0, 7), randInt(0, 7));
            if (candidate == loserKingSq) continue;
            if (std::abs(fileOf(candidate) - lf) <= 1 && std::abs(rankOf(candidate) - lr) <= 1) continue;
            winnerKingSq = candidate;
            break;
        }
        if (winnerKingSq == NO_SQUARE) continue;

        Grid grid{};
        grid[loserKingSq] = Piece{PieceType::KING, loser};
        grid[winnerKingSq] = Piece{PieceType::KING, winner};

        // Sometimes box the loser's king in with 1-2 of its own pawns on
        // empty, non-back-rank neighbor squares. Makes weaker attackers
        // (bishop/knight) mate far more often; harmless either way since
        // the real legality check below is what actually decides.
        if (randInt(0, 1) == 0) {
            std::vector<Square> neighbors;
            for (int df = -1; df <= 1; df++) {
                for (int dr = -1; dr <= 1; dr++) {
                    if (df == 0 && dr == 0) continue;
                    int f = lf + df, r = lr + dr;
                    if (!onBoard(f, r) || r == 0 || r == 7) continue;
                    Square s = makeSquare(f, r);
                    if (s == winnerKingSq) continue;
                    neighbors.push_back(s);
                }
            }
            std::shuffle(neighbors.begin(), neighbors.end(), rng());
            int toPlace = std::min<int>(static_cast<int>(neighbors.size()), randInt(0, 2));
            for (int i = 0; i < toPlace; i++) grid[neighbors[i]] = Piece{PieceType::PAWN, loser};
        }

        std::vector<PieceType> types(std::begin(kAttackerTypes), std::end(kAttackerTypes));
        std::shuffle(types.begin(), types.end(), rng());

        std::vector<Square> destCandidates;
        for (int s = 0; s < 64; s++) if (grid[s].isEmpty()) destCandidates.push_back(s);
        std::shuffle(destCandidates.begin(), destCandidates.end(), rng());
        if (destCandidates.size() > 24) destCandidates.resize(24); // keep each attempt bounded

        for (PieceType attackerType : types) {
            for (Square dest : destCandidates) {
                Grid afterGrid = grid;
                afterGrid[dest] = Piece{attackerType, winner};

                Board after;
                if (!after.loadFEN(gridToFEN(afterGrid, loser))) continue;
                if (!after.isInCheck(loser)) continue;
                if (!after.generateLegalMoves().empty()) continue; // has an escape — not mate

                // Checkmated position found. Now find a legal "before" —
                // some square the attacker could have come from.
                std::vector<Square> origins = candidateOrigins(attackerType, dest, afterGrid);
                std::shuffle(origins.begin(), origins.end(), rng());

                for (Square origin : origins) {
                    Grid beforeGrid = afterGrid;
                    beforeGrid[dest] = Piece{};
                    beforeGrid[origin] = Piece{attackerType, winner};

                    Board before;
                    if (!before.loadFEN(gridToFEN(beforeGrid, winner))) continue;
                    if (before.isInCheck(loser)) continue;  // would already be mate a ply early
                    if (before.isInCheck(winner)) continue; // illegal (winner left in check)

                    std::vector<Move> legal = before.generateLegalMoves();
                    auto it = std::find_if(legal.begin(), legal.end(), [&](const Move& m) {
                        return m.from == origin && m.to == dest;
                    });
                    if (it == legal.end()) continue;

                    MateIn1 result;
                    result.before = before;
                    result.after = after;
                    result.mateMove = *it;
                    result.mateMove.givesCheck = true;
                    result.mateMove.givesCheckmate = true;
                    result.winner = winner;
                    return result;
                }
            }
        }
        // No luck with this random skeleton — try another.
    }
    return std::nullopt;
}

} // namespace chess
