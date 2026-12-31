// bb_search.hpp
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
#include <functional>
#include <vector>
#include "bb_position.hpp"

namespace chess::bb {

constexpr int MATE_SCORE = 30000;
constexpr int MATE_BOUND = 29700;
constexpr int INF_SCORE = 32000;
constexpr int MAX_PLY = 96;

inline bool isMateScore(int score) { return score >= MATE_BOUND || score <= -MATE_BOUND; }
inline int mateMovesFromScore(int score) {
    int plies = score > 0 ? MATE_SCORE - score : MATE_SCORE + score;
    return (plies + 1) / 2;
}

struct SearchLimits {
    int depth = 6;
    uint64_t nodes = 0;
    bool reliable = false;
};

struct DepthRecord {
    Mv best;
    int score = 0;
};

struct SearchResult {
    Mv best;
    int score = 0;
    int depth = 0;
    uint64_t nodes = 0;
    bool aborted = false;
    std::vector<Mv> pv;
    std::vector<DepthRecord> perDepth;
};

class Searcher {
public:
    explicit Searcher(int ttBits = 18);

    void newGame();
    SearchResult search(Position& pos, const SearchLimits& limits);
    int scoreMove(Position& pos, Mv move, int depth, int alpha, int beta, uint64_t nodeBudget, bool reliable);
    int quiesceScore(Position& pos);

    void setStopCallback(std::function<bool()> cb) { stopCb_ = std::move(cb); }
    bool aborted() const { return stop_; }
    uint64_t nodes() const { return nodes_; }

private:
    struct TTEntry {
        uint64_t key = 0;
        int16_t score = 0;
        uint16_t move = 0;
        int8_t depth = -1;
        uint8_t bound = 0;
    };

    std::vector<TTEntry> tt_;
    uint64_t ttMask_;
    int history_[2][64][64];
    Mv killers_[MAX_PLY][2];
    Mv pv_[MAX_PLY][MAX_PLY];
    int pvLen_[MAX_PLY];
    uint64_t nodes_ = 0;
    uint64_t nodeLimit_ = 0;
    bool stop_ = false;
    bool reliable_ = false;
    bool ttReliable_ = false;
    std::function<bool()> stopCb_;

    void prepare(bool reliable, uint64_t nodeBudget);
    void clearTT();
    int negamax(Position& pos, int depth, int alpha, int beta, int ply, bool allowNull);
    int quiesce(Position& pos, int alpha, int beta, int ply);
    int orderScore(const Position& pos, Mv m, Mv ttMove, int ply) const;
    void checkLimits();
};

bool canForceMate(Position& pos, int plies, const std::function<bool()>& stop = {});
int shortestMate(Position& pos, int maxMoves);
Mv bestDefence(Position& pos, int maxMoves);

}
