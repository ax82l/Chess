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
#include "logger.hpp"
#include "puzzle_bank.hpp"
#include "puzzle_generator.hpp"
#include <algorithm>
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

int PuzzleWorker::defaultThreadCount() {
    unsigned hc = std::thread::hardware_concurrency();
    if (hc == 0) hc = 2;
    return static_cast<int>(std::min<unsigned>(hc, 8));
}

uint64_t PuzzleWorker::gamesPlayed() const {
    uint64_t total = 0;
    for (const auto& s : slots_) total += s->games.load();
    return total;
}

uint64_t PuzzleWorker::positionsScanned() const {
    uint64_t total = 0;
    for (const auto& s : slots_) total += s->positions.load();
    return total;
}

uint64_t PuzzleWorker::candidatesFound() const {
    uint64_t total = 0;
    for (const auto& s : slots_) total += s->candidates.load();
    return total;
}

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

void PuzzleWorker::start(uint64_t seed, std::vector<std::string> knownIds, uint64_t wantedBuckets, int threads) {
    if (running()) {
        wanted_.store(wantedBuckets);
        return;
    }
    stop();
    if (threads <= 0) threads = defaultThreadCount();
    wanted_.store(wantedBuckets);
    produced_.store(0);
    lastFoundAtMs_.store(0);
    startedAtMs_.store(nowMs());
    stopRequested_.store(false);
    {
        std::lock_guard<std::mutex> lock(mutex_);
        known_ = std::set<std::string>(knownIds.begin(), knownIds.end());
    }
    slots_.clear();
    for (int i = 0; i < threads; i++) slots_.push_back(std::make_unique<Slot>());
    threadCount_.store(threads);
    alive_.store(threads);
    LOG_INFO("worker", "starting " << threads << " generator thread(s), " << knownIds.size() << " known puzzle ids");
    for (int i = 0; i < threads; i++) {
        uint64_t threadSeed = seed + 0x9E3779B97F4A7C15ULL * static_cast<uint64_t>(i + 1);
        threads_.emplace_back([this, i, threadSeed]() { run(static_cast<size_t>(i), threadSeed); });
    }
}

void PuzzleWorker::stop() {
    stopRequested_.store(true);
    for (std::thread& t : threads_) if (t.joinable()) t.join();
    threads_.clear();
    alive_.store(0);
    startedAtMs_.store(0);
    threadCount_.store(0);
}

std::vector<Puzzle> PuzzleWorker::drain() {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<Puzzle> out;
    out.swap(ready_);
    return out;
}

void PuzzleWorker::run(size_t index, uint64_t seed) {
#ifdef __linux__
    setpriority(PRIO_PROCESS, static_cast<id_t>(syscall(SYS_gettid)), 12);
#endif
    Slot& slot = *slots_[index];
    PuzzleGenerator generator(seed);
    generator.setKnownCheck([this](const std::string& id) {
        std::lock_guard<std::mutex> lock(mutex_);
        return known_.count(id) != 0;
    });
    generator.setRatingFilter([this](int rating) {
        uint64_t mask = wanted_.load();
        int center = bucketOf(rating);
        for (int b = center - 1; b <= center + 1; b++) {
            if (b >= 0 && b < BUCKET_COUNT && (mask & (1ULL << b))) return true;
        }
        return false;
    });
    generator.setProgressCallback([&slot](const GeneratorStats& st) {
        slot.games.store(st.games);
        slot.positions.store(st.positions);
        slot.candidates.store(st.candidates);
    });
    auto cancelled = [this]() { return stopRequested_.load(); };

    while (!stopRequested_.load()) {
        if (wanted_.load() == 0) break;
        std::optional<Puzzle> puzzle = generator.next(cancelled);
        slot.games.store(generator.stats().games);
        if (!puzzle) break;
        uint64_t mask = wanted_.load();
        if (!(mask & (1ULL << bucketOf(puzzle->rating.rating)))) continue;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (!known_.insert(puzzle->id).second) continue;
            ready_.push_back(*puzzle);
        }
        produced_.fetch_add(1);
        lastFoundAtMs_.store(nowMs());
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
    }
    alive_.fetch_sub(1);
}

}
