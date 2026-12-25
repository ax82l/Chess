// puzzle_bank.hpp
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
#include <map>
#include <random>
#include <string>
#include <vector>
#include "puzzle_types.hpp"

namespace chess::puzzle {

constexpr int BUCKET_WIDTH = 100;
constexpr int BUCKET_COUNT = (MAX_PUZZLE_RATING - MIN_PUZZLE_RATING) / BUCKET_WIDTH;
constexpr int BUCKET_CAP = 60;

struct PuzzleQuery {
    double targetRating = 1500.0;
    int window = 100;
    uint64_t requiredThemes = 0;
    const std::vector<std::string>* exclude = nullptr;
    const std::map<std::string, char>* attempted = nullptr;
};

int bucketOf(double rating);

class PuzzleBank {
public:
    bool contains(const std::string& id) const { return index_.count(id) != 0; }
    size_t size() const { return puzzles_.size(); }
    const std::vector<Puzzle>& all() const { return puzzles_; }

    bool add(const Puzzle& puzzle, bool enforceCap);
    const Puzzle* find(const std::string& id) const;
    Puzzle* findMutable(const std::string& id);

    const Puzzle* pick(const PuzzleQuery& query, std::mt19937_64& rng) const;
    int countNear(double rating, int window, uint64_t requiredThemes = 0,
                  const std::map<std::string, char>* skip = nullptr) const;
    int bucketCount(int bucket) const;
    std::vector<int> bucketCounts() const;
    uint64_t wantedBuckets() const;
    std::vector<std::string> ids() const;

    bool loadFile(const std::string& path, bool overrideExisting);
    bool saveFile(const std::string& path) const;
    void clear();

private:
    std::vector<Puzzle> puzzles_;
    std::map<std::string, size_t> index_;
    int buckets_[BUCKET_COUNT] = {};
};

std::string serializePuzzle(const Puzzle& puzzle);
bool parsePuzzleLine(const std::string& line, Puzzle& out);

}
