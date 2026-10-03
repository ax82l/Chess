// puzzle_worker.cpp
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
#include "puzzle_worker.hpp"
#include "puzzle_bank.hpp"
#include "puzzle_generator.hpp"
#include <chrono>
#include <set>

#ifdef __linux__
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

namespace chess::puzzle {

namespace {

long long nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

}

PuzzleWorker::~PuzzleWorker() { stop(); }

int PuzzleWorker::runningSeconds() const {
    long long started = startedAtMs_.load();
    if (started == 0) return 0;
    return static_cast<int>((nowMs() - started) / 1000);
}

int PuzzleWorker::secondsSinceLastFind() const {
    long long last = lastFoundAtMs_.load();
    if (last == 0) return -1;
    return static_cast<int>((nowMs() - last) / 1000);
}

void PuzzleWorker::start(uint64_t seed, std::vector<std::string> knownIds, uint64_t wantedBuckets) {
    if (running_.load()) {
        wanted_.store(wantedBuckets);
        return;
    }
    stop();
    wanted_.store(wantedBuckets);
    games_.store(0);
    produced_.store(0);
    positions_.store(0);
    candidates_.store(0);
    lastFoundAtMs_.store(0);
    startedAtMs_.store(nowMs());
    stopRequested_.store(false);
    running_.store(true);
    thread_ = std::thread([this, seed, ids = std::move(knownIds)]() mutable { run(seed, std::move(ids)); });
}

void PuzzleWorker::stop() {
    stopRequested_.store(true);
    if (thread_.joinable()) thread_.join();
    running_.store(false);
    startedAtMs_.store(0);
}

std::vector<Puzzle> PuzzleWorker::drain() {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<Puzzle> out;
    out.swap(ready_);
    return out;
}

void PuzzleWorker::run(uint64_t seed, std::vector<std::string> knownIds) {
#ifdef __linux__
    setpriority(PRIO_PROCESS, static_cast<id_t>(syscall(SYS_gettid)), 12);
#endif
    std::set<std::string> known(knownIds.begin(), knownIds.end());
    PuzzleGenerator generator(seed);
    generator.setKnownCheck([&known](const std::string& id) { return known.count(id) != 0; });
    generator.setRatingFilter([this](int rating) {
        uint64_t mask = wanted_.load();
        int center = bucketOf(rating);
        for (int b = center - 1; b <= center + 1; b++) {
            if (b >= 0 && b < BUCKET_COUNT && (mask & (1ULL << b))) return true;
        }
        return false;
    });
    generator.setProgressCallback([this](const GeneratorStats& st) {
        games_.store(st.games);
        positions_.store(st.positions);
        candidates_.store(st.candidates);
    });
    auto cancelled = [this]() { return stopRequested_.load(); };

    while (!stopRequested_.load()) {
        if (wanted_.load() == 0) break;
        std::optional<Puzzle> puzzle = generator.next(cancelled);
        games_.store(generator.stats().games);
        if (!puzzle) break;
        uint64_t mask = wanted_.load();
        if (!(mask & (1ULL << bucketOf(puzzle->rating.rating)))) continue;
        known.insert(puzzle->id);
        produced_.fetch_add(1);
        lastFoundAtMs_.store(nowMs());
        {
            std::lock_guard<std::mutex> lock(mutex_);
            ready_.push_back(*puzzle);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
    }
    running_.store(false);
}

}
