// puzzle_gen.cpp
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
#include "puzzle_gen.hpp"
#include <random>

namespace chess {
namespace {

std::mt19937& rng() {
    static std::mt19937 gen(std::random_device{}());
    return gen;
}
int randInt(int lo, int hi) {
    if (hi <= lo) return lo;
    std::uniform_int_distribution<int> d(lo, hi);
    return d(rng());
}

} // namespace

std::optional<GeneratedPuzzle> generatePuzzle(const PuzzleGenParams& params) {
    int candidatesChecked = 0;

    while (candidatesChecked < params.maxCandidatePositions) {
        Board board;
        board.setStartPosition();
        int targetPlies = randInt(params.minPlies, params.maxPlies);

        for (int ply = 0; ply < targetPlies; ply++) {
            std::vector<Move> moves = board.generateLegalMoves();
            if (moves.empty()) break; // the random game itself ended — start a fresh one

            // Mild bias toward captures: makes material imbalances (and
            // therefore real mating chances) show up far more often than
            // fully uniform random play would, while every move played is
            // still completely legal — the position is a real, reachable
            // game state either way.
            std::vector<Move> captures;
            for (const Move& m : moves) if (m.isCapture()) captures.push_back(m);
            Move chosen = (!captures.empty() && randInt(0, 99) < 55)
                ? captures[randInt(0, static_cast<int>(captures.size()) - 1)]
                : moves[randInt(0, static_cast<int>(moves.size()) - 1)];

            UndoInfo undo;
            board.makeMove(chosen, undo); // no need to unmake — this IS the game we're keeping

            // Only start checking once the game has some development
            // behind it, and not on every single ply (mate-search isn't
            // free) — every 3rd ply from move 6 onward is a reasonable
            // balance of variety vs. cost.
            if (ply < 6 || ply % 3 != 0) continue;

            std::vector<Move> replies = board.generateLegalMoves();
            if (replies.empty()) break; // already checkmate/stalemate — start a fresh game

            candidatesChecked++;
            MateSearchLimits limits;
            limits.maxOurMoves = params.maxOurMoves;
            limits.timeBudget = params.timePerAttempt;
            auto found = findForcedMate(board, limits);
            if (found && found->mateInMoves >= params.minOurMoves) {
                GeneratedPuzzle puzzle;
                puzzle.position = board;
                puzzle.line = found->line;
                puzzle.mateInMoves = found->mateInMoves;
                puzzle.winner = board.sideToMove();
                return puzzle;
            }
            if (candidatesChecked >= params.maxCandidatePositions) break;
        }
        // Ran out of plies (or the random game ended) without finding a
        // forced mate — try an entirely fresh random game.
    }
    return std::nullopt;
}

} // namespace chess
