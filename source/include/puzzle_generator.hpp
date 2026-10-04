// puzzle_generator.hpp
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
#include <deque>
#include <functional>
#include <optional>
#include <random>
#include <string>
#include <vector>
#include "bb_position.hpp"
#include "bb_search.hpp"
#include "puzzle_types.hpp"

namespace chess::puzzle {

struct GeneratorConfig {
    int scanDepth = 5;
    int verifyDepth = 8;
    uint64_t scanNodes = 50000;
    uint64_t verifyNodes = 1200000;
    int maxPlies = 150;
    int maxSolverMoves = 7;
    int maxPerGame = 2;
    int minGapPlies = 12;
    int hardShare = 40;
    int hardProbes = 10;
    bool mateHunt = true;
    int mateHuntMaxMoves = 3;
    int syntheticShare = 60;
    int syntheticSamples = 700;
    int syntheticMaxMoves = 5;
    int minVerifyDepth = 6;
};

struct GeneratorStats {
    uint64_t games = 0;
    uint64_t positions = 0;
    uint64_t candidates = 0;
    uint64_t accepted = 0;
};

class PuzzleGenerator {
public:
    explicit PuzzleGenerator(uint64_t seed, GeneratorConfig config = GeneratorConfig{});

    using CancelFn = std::function<bool()>;
    using KnownFn = std::function<bool(const std::string&)>;
    using RatingFilter = std::function<bool(int)>;
    using ProgressFn = std::function<void(const GeneratorStats&)>;

    void setKnownCheck(KnownFn fn) { known_ = std::move(fn); }
    void setRatingFilter(RatingFilter fn) { ratingFilter_ = std::move(fn); }
    void setProgressCallback(ProgressFn fn) { progress_ = std::move(fn); }
    std::optional<Puzzle> next(const CancelFn& cancelFn);
    std::optional<Puzzle> build(const std::string& fenBeforeBlunder, const std::string& blunderUci, bool equality = false);
    std::optional<Puzzle> buildMate(const std::string& fenBeforeBlunder, const std::string& blunderUci, int mateMoves);
    bool randomTacticalPosition(std::string& fenOut);
    static bool retroMove(const bb::Position& position, std::mt19937_64& rng, std::string& fenBefore, std::string& moveUci);
    static int estimateMateRating(int mateMoves);
    const GeneratorStats& stats() const { return stats_; }

private:
    struct Unique {
        bool ok = false;
        bb::Mv best;
        int score = 0;
        int solveDepth = 1;
        int breadth = 1;
        int depth = 0;
        int legalMoves = 0;
        bool mate = false;
    };

    GeneratorConfig cfg_;
    std::mt19937_64 rng_;
    bb::Searcher player_;
    bb::Searcher scanner_;
    bb::Searcher analyst_;
    std::deque<Puzzle> pending_;
    KnownFn known_;
    RatingFilter ratingFilter_;
    ProgressFn progress_;
    CancelFn cancel_;
    GeneratorStats stats_;

    void playAndScan(const CancelFn& cancelled);
    void notifyProgress() const { if (progress_) progress_(stats_); }
    bool cancelled() const { return cancel_ && cancel_(); }
    bb::Mv chooseMove(bb::Position& pos, int depth, int temperature, bool wild);
    Unique analyzeUnique(bb::Position& pos, int depth, uint64_t nodes, bool reliable, bool equality, int margin, bool minimal);
    int gapTier(bb::Position& pos, bb::Mv best, int score, int depth);
    std::optional<Puzzle> buildFrom(bb::Position before, bb::Mv blunder, bool equality, bool cheap, int minDepth = 0);
    void syntheticRound(const CancelFn& cancelled);
    bool collect(std::optional<Puzzle>&& puzzle, int& acceptedHere);
    bool randomTacticalPositionRaw(std::string& fenOut);
};

}
