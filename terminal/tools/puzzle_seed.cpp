// puzzle_seed.cpp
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
#include "puzzle_generator.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>

using namespace chess::puzzle;

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: puzzle_seed <output file> <count> [rng seed] [minutes]\n");
        return 2;
    }
    const std::string path = argv[1];
    const size_t target = static_cast<size_t>(std::strtoull(argv[2], nullptr, 10));
    const uint64_t seed = argc > 3 ? std::strtoull(argv[3], nullptr, 10) : 1;
    const double minutes = argc > 4 ? std::strtod(argv[4], nullptr) : 0.0;

    PuzzleBank bank;
    bank.loadFile(path, false);
    std::fprintf(stderr, "loaded %zu existing puzzles\n", bank.size());

    GeneratorConfig config;
    config.hardShare = 60;
    PuzzleGenerator generator(seed, config);
    generator.setKnownCheck([&bank](const std::string& id) { return bank.contains(id); });
    generator.setRatingFilter([&bank](int rating) {
        uint64_t mask = bank.wantedBuckets();
        int center = bucketOf(rating);
        for (int b = center - 1; b <= center + 1; b++) {
            if (b >= 0 && b < BUCKET_COUNT && (mask & (1ULL << b))) return true;
        }
        return false;
    });

    auto start = std::chrono::steady_clock::now();
    auto expired = [&]() {
        if (minutes <= 0.0) return false;
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() > minutes * 60.0;
    };

    size_t sinceSave = 0;
    while (bank.size() < target && !expired()) {
        auto puzzle = generator.next(expired);
        if (!puzzle) break;
        if (!bank.add(*puzzle, true)) continue;
        sinceSave++;
        if (sinceSave >= 10) {
            bank.saveFile(path);
            sinceSave = 0;
            double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            std::fprintf(stderr, "%zu puzzles  %.0fs  games %llu\n", bank.size(), sec,
                         static_cast<unsigned long long>(generator.stats().games));
        }
    }
    bank.saveFile(path);
    std::fprintf(stderr, "done: %zu puzzles written to %s\n", bank.size(), path.c_str());
    return 0;
}
