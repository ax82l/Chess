// puzzle_bank.cpp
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
#include "puzzle_bank.hpp"
#include "bb_position.hpp"
#include <set>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include "durable_file.hpp"
#include <unistd.h>

namespace chess::puzzle {

int bucketOf(double rating) {
    int b = static_cast<int>((rating - MIN_PUZZLE_RATING) / BUCKET_WIDTH);
    return std::clamp(b, 0, BUCKET_COUNT - 1);
}

std::string serializePuzzle(const Puzzle& p) {
    std::ostringstream out;
    out << p.id << '|' << p.fen << '|';
    for (size_t i = 0; i < p.moves.size(); i++) {
        if (i) out << ' ';
        out << p.moves[i];
    }
    out << '|' << themesToString(p.themes) << '|' << static_cast<int>(p.rating.rating + 0.5) << '|'
        << static_cast<int>(p.rating.deviation + 0.5) << '|' << p.rating.volatility << '|' << p.plays;
    return out.str();
}

bool parsePuzzleLine(const std::string& line, Puzzle& out) {
    std::vector<std::string> parts;
    std::string cur;
    for (char c : line) {
        if (c == '|') {
            parts.push_back(cur);
            cur.clear();
        } else {
            cur += c;
        }
    }
    parts.push_back(cur);
    if (parts.size() < 5) return false;

    Puzzle p;
    p.id = parts[0];
    p.fen = parts[1];
    std::stringstream mv(parts[2]);
    std::string word;
    while (mv >> word) p.moves.push_back(word);
    p.themes = themesFromString(parts[3]);
    char* end = nullptr;
    double rating = std::strtod(parts[4].c_str(), &end);
    if (end == parts[4].c_str() || !std::isfinite(rating)) return false;
    p.rating.rating = std::clamp(rating, static_cast<double>(MIN_PUZZLE_RATING), static_cast<double>(MAX_PUZZLE_RATING));
    p.rating.deviation = 220.0;
    p.rating.volatility = 0.06;
    if (parts.size() > 5) {
        double rd = std::strtod(parts[5].c_str(), nullptr);
        if (rd >= glicko2::MIN_DEVIATION && rd <= glicko2::MAX_DEVIATION) p.rating.deviation = rd;
    }
    if (parts.size() > 6) {
        double vol = std::strtod(parts[6].c_str(), nullptr);
        if (vol > 0.0 && vol < 1.0) p.rating.volatility = vol;
    }
    if (parts.size() > 7) p.plays = std::max(0, std::atoi(parts[7].c_str()));
    if (!p.valid()) return false;

    bb::Position pos;
    if (!pos.setFen(p.fen)) return false;
    for (const std::string& uci : p.moves) {
        bb::Mv m = pos.parseUci(uci);
        if (m.isNull()) return false;
        pos.makeMove(m);
    }
    out = std::move(p);
    return true;
}

bool PuzzleBank::add(const Puzzle& puzzle, bool enforceCap) {
    if (!puzzle.valid() || contains(puzzle.id)) return false;
    int b = bucketOf(puzzle.rating.rating);
    if (enforceCap && buckets_[b] >= BUCKET_CAP) return false;
    index_[puzzle.id] = puzzles_.size();
    puzzles_.push_back(puzzle);
    buckets_[b]++;
    return true;
}

const Puzzle* PuzzleBank::find(const std::string& id) const {
    auto it = index_.find(id);
    return it == index_.end() ? nullptr : &puzzles_[it->second];
}

Puzzle* PuzzleBank::findMutable(const std::string& id) {
    auto it = index_.find(id);
    return it == index_.end() ? nullptr : &puzzles_[it->second];
}

const Puzzle* PuzzleBank::pick(const PuzzleQuery& q, std::mt19937_64& rng) const {
    if (puzzles_.empty()) return nullptr;
    auto excluded = [&](const std::string& id) {
        if (!q.exclude) return false;
        return std::find(q.exclude->begin(), q.exclude->end(), id) != q.exclude->end();
    };
    auto done = [&](const std::string& id) {
        return q.attempted && q.attempted->count(id) != 0;
    };
    auto matches = [&](const Puzzle& p) {
        return q.requiredThemes == 0 || (p.themes & q.requiredThemes) == q.requiredThemes;
    };

    for (int pass = 0; pass < 3; pass++) {
        double window = q.window;
        for (int widen = 0; widen < 10; widen++) {
            std::vector<const Puzzle*> pool;
            for (const Puzzle& p : puzzles_) {
                if (!matches(p)) continue;
                if (pass < 2 && done(p.id)) continue;
                if (pass == 0 && excluded(p.id)) continue;
                if (std::abs(p.rating.rating - q.targetRating) <= window) pool.push_back(&p);
            }
            if (pool.size() >= (widen < 4 ? 3u : 1u)) {
                std::vector<double> weights;
                double total = 0.0;
                for (const Puzzle* p : pool) {
                    double w = 1.0 / (1.0 + p->plays);
                    weights.push_back(w);
                    total += w;
                }
                std::uniform_real_distribution<double> dist(0.0, total);
                double pickAt = dist(rng);
                for (size_t i = 0; i < pool.size(); i++) {
                    pickAt -= weights[i];
                    if (pickAt <= 0.0) return pool[i];
                }
                return pool.back();
            }
            window *= 1.6;
        }
    }
    return nullptr;
}

int PuzzleBank::countNear(double rating, int window, uint64_t requiredThemes,
                          const std::map<std::string, char>* skip) const {
    int n = 0;
    for (const Puzzle& p : puzzles_) {
        if (skip && skip->count(p.id)) continue;
        if (requiredThemes && (p.themes & requiredThemes) != requiredThemes) continue;
        if (std::abs(p.rating.rating - rating) <= window) n++;
    }
    return n;
}

int PuzzleBank::bucketCount(int bucket) const {
    return (bucket < 0 || bucket >= BUCKET_COUNT) ? 0 : buckets_[bucket];
}

std::vector<int> PuzzleBank::bucketCounts() const {
    return std::vector<int>(buckets_, buckets_ + BUCKET_COUNT);
}

uint64_t PuzzleBank::wantedBuckets() const {
    uint64_t mask = 0;
    for (int i = 0; i < BUCKET_COUNT && i < 64; i++) {
        if (buckets_[i] < BUCKET_CAP) mask |= (1ULL << i);
    }
    return mask;
}

std::vector<std::string> PuzzleBank::ids() const {
    std::vector<std::string> out;
    out.reserve(puzzles_.size());
    for (const Puzzle& p : puzzles_) out.push_back(p.id);
    return out;
}

void PuzzleBank::clear() {
    puzzles_.clear();
    index_.clear();
    for (int& b : buckets_) b = 0;
}

bool PuzzleBank::loadFile(const std::string& path, bool overrideExisting) {
    std::ifstream in(path);
    if (!in.is_open()) return false;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        Puzzle p;
        if (!parsePuzzleLine(line, p)) continue;
        static const std::set<std::string> retired = {"dw5gqj", "mdxxxx", "xmj46v", "89670l", "edz84g", "4palkl",
            "yfrunb", "2l5xli", "pw834d", "tkl6iu", "13833t", "ynyymx", "wnkg8c"};
        if (retired.count(p.id)) continue;
        if (Puzzle* existing = findMutable(p.id)) {
            if (overrideExisting) {
                int oldBucket = bucketOf(existing->rating.rating);
                int newBucket = bucketOf(p.rating.rating);
                buckets_[oldBucket]--;
                buckets_[newBucket]++;
                existing->rating = p.rating;
                existing->plays = p.plays;
            }
            continue;
        }
        add(p, false);
    }
    return true;
}

bool PuzzleBank::saveFile(const std::string& path) const {
    if (path.empty()) return false;
    std::string tmp = path + ".tmp." + std::to_string(static_cast<long>(getpid()));
    {
        std::ofstream out(tmp, std::ios::trunc);
        if (!out.is_open()) return false;
        for (const Puzzle& p : puzzles_) out << serializePuzzle(p) << '\n';
        out.flush();
        if (!out.good()) {
            out.close();
            std::remove(tmp.c_str());
            return false;
        }
    }
    return commitTempFile(tmp, path);
}

}
