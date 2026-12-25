// puzzle_worker.hpp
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
#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>
#include "puzzle_types.hpp"

namespace chess::puzzle {

class PuzzleWorker {
public:
    PuzzleWorker() = default;
    ~PuzzleWorker();
    PuzzleWorker(const PuzzleWorker&) = delete;
    PuzzleWorker& operator=(const PuzzleWorker&) = delete;

    static int defaultThreadCount();

    void start(uint64_t seed, std::vector<std::string> knownIds, uint64_t wantedBuckets, int threads = 0);
    void stop();
    bool running() const { return alive_.load() > 0; }
    void setWantedBuckets(uint64_t mask) { wanted_.store(mask); }

    std::vector<Puzzle> drain();
    int threadCount() const { return threadCount_.load(); }
    uint64_t gamesPlayed() const;
    uint64_t produced() const { return produced_.load(); }
    uint64_t positionsScanned() const;
    uint64_t candidatesFound() const;
    uint64_t wantedBuckets() const { return wanted_.load(); }
    int runningSeconds() const;
    int secondsSinceLastFind() const;

private:
    struct Slot {
        std::atomic<uint64_t> games{0};
        std::atomic<uint64_t> positions{0};
        std::atomic<uint64_t> candidates{0};
    };

    std::vector<std::thread> threads_;
    std::vector<std::unique_ptr<Slot>> slots_;
    std::atomic<bool> stopRequested_{false};
    std::atomic<int> alive_{0};
    std::atomic<int> threadCount_{0};
    std::atomic<uint64_t> wanted_{0};
    std::atomic<uint64_t> produced_{0};
    std::atomic<long long> startedAtMs_{0};
    std::atomic<long long> lastFoundAtMs_{0};
    std::mutex mutex_;
    std::vector<Puzzle> ready_;
    std::set<std::string> known_;

    void run(size_t index, uint64_t seed);
};

}
