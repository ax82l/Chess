// puzzle_app.cpp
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
#include "puzzle_app.hpp"
#include "logger.hpp"
#include <algorithm>
#include <sstream>

namespace chess::puzzle {

namespace {

uint64_t rangeMask(double center, int radius) {
    uint64_t mask = 0;
    int lo = bucketOf(center - radius);
    int hi = bucketOf(center + radius);
    for (int b = lo; b <= hi && b < 64; b++) mask |= (1ULL << b);
    return mask;
}

uint64_t desiredMask(const PuzzleApp& app) {
    if (app.bank.size() < 60) return app.bank.wantedBuckets();
    uint64_t near = rangeMask(app.profile.targetRating(), 400);
    return app.bank.wantedBuckets() & near;
}

constexpr int ENOUGH_NEAR = 40;
constexpr int WIDEN_AFTER_SECONDS = 45;

uint64_t themeMaskOf(const PuzzleApp& app) {
    return app.profile.themeFilter >= 0 ? themeBit(static_cast<Theme>(app.profile.themeFilter)) : 0;
}

bool bankThinNearPlayer(const PuzzleApp& app) {
    return unattemptedNear(app) < ENOUGH_NEAR || app.bank.size() < 60;
}

std::string clockLabel(int seconds) {
    std::ostringstream s;
    s << seconds / 60 << ':' << (seconds % 60 < 10 ? "0" : "") << seconds % 60;
    return s.str();
}

std::string ratingRanges(uint64_t mask) {
    std::string out;
    int b = 0;
    while (b < BUCKET_COUNT) {
        if (!(mask & (1ULL << b))) { b++; continue; }
        int start = b;
        while (b + 1 < BUCKET_COUNT && (mask & (1ULL << (b + 1)))) b++;
        if (!out.empty()) out += ", ";
        out += std::to_string(MIN_PUZZLE_RATING + start * BUCKET_WIDTH) + "-" + std::to_string(MIN_PUZZLE_RATING + (b + 1) * BUCKET_WIDTH - 1);
        b++;
    }
    return out.empty() ? "none" : out;
}

}

PuzzleApp::~PuzzleApp() { worker.stop(); }

int unattemptedNear(const PuzzleApp& app) {
    return app.bank.countNear(app.profile.targetRating(), 300, themeMaskOf(app), &app.profile.attempted);
}

void loadPuzzleData(PuzzleApp& app, const std::string& exeDir) {
    if (app.loaded) return;
    app.loaded = true;
    app.profilePath = puzzleProfilePath();
    app.bankPath = puzzleBankPath();
    for (const char* rel : {"/puzzles/seed_puzzles.txt", "/../puzzles/seed_puzzles.txt", "/../../puzzles/seed_puzzles.txt"}) {
        if (app.bank.loadFile(exeDir + rel, false)) break;
    }
    if (!app.bankPath.empty()) app.bank.loadFile(app.bankPath, true);
    bool profileLoaded = !app.profilePath.empty() && loadProfile(app.profile, app.profilePath);
    LOG_INFO("puzzle", "data loaded: " << app.bank.size() << " puzzles in the bank, profile "
                       << (profileLoaded ? "loaded" : "not found (defaults)") << ", rating " << static_cast<int>(app.profile.rating.rating + 0.5));
}

void savePuzzleData(PuzzleApp& app) {
    bool profileOk = true;
    bool bankOk = true;
    bool bankWritten = false;
    if (!app.profilePath.empty()) profileOk = saveProfile(app.profile, app.profilePath);
    if (!app.bankPath.empty() && app.bankDirty) {
        bankOk = app.bank.saveFile(app.bankPath);
        bankWritten = true;
        app.bankDirty = false;
    }
    if (!profileOk) LOG_ERROR("puzzle", "saving the profile failed");
    if (!bankOk) LOG_ERROR("puzzle", "saving the bank failed");
    LOG_DEBUG("puzzle", "saved profile" << (bankWritten ? " and bank (" : "") << (bankWritten ? std::to_string(app.bank.size()) + " puzzles)" : ""));
    app.lastBankSave = PuzzleApp::Clock::now();
}

bool startNextPuzzle(PuzzleApp& app, PuzzleApp::Clock::time_point now) {
    PuzzleQuery q;
    q.targetRating = app.profile.targetRating();
    q.window = 100 + static_cast<int>(std::min(200.0, app.profile.rating.deviation / 2.0));
    q.requiredThemes = app.profile.themeFilter >= 0 ? themeBit(static_cast<Theme>(app.profile.themeFilter)) : 0;
    q.exclude = &app.profile.recent;
    q.attempted = &app.profile.attempted;
    const Puzzle* pick = app.bank.pick(q, app.rng);
    if (!pick) {
        app.awaitingPuzzle = true;
        refreshWorker(app);
        return false;
    }
    app.awaitingPuzzle = false;
    if (!app.session.start(*pick, now)) return false;
    rememberPuzzle(app.profile, pick->id);
    app.priorStatus = app.profile.priorOf(pick->id);
    app.session.setLocked(app.priorStatus == PriorResult::Failed);
    app.lastResult.reset();
    app.lastPuzzleId = pick->id;
    app.actionFocused = false;
    app.actionList.index = 0;
    return true;
}

void widenWantedRange(PuzzleApp& app) {
    app.widened = true;
    LOG_INFO("puzzle", "nothing found for " << app.worker.runningSeconds() << " s, wanted range widened");
    app.worker.setWantedBuckets(app.bank.wantedBuckets());
}

void refreshWorker(PuzzleApp& app) {
    bool wanted = app.profile.backgroundGeneration || app.awaitingPuzzle;
    uint64_t mask = app.awaitingPuzzle ? app.bank.wantedBuckets() : desiredMask(app);
    bool needed = wanted && mask != 0 && (app.awaitingPuzzle || bankThinNearPlayer(app));
    if (!needed) {
        if (app.worker.running()) {
            LOG_INFO("puzzle", "generator stopping (produced " << app.worker.produced() << ", games " << app.worker.gamesPlayed() << ")");
            app.worker.stop();
        }
        app.widened = false;
        return;
    }
    if (!app.worker.running()) app.widened = false;
    if (app.widened) mask = app.bank.wantedBuckets();
    if (!app.worker.running()) {
        LOG_INFO("puzzle", "generator starting (" << (app.awaitingPuzzle ? "on demand" : "background") << ", wanted buckets 0x"
                           << std::hex << mask << std::dec << (app.widened ? ", widened" : "") << ")");
    }
    if (!app.worker.running()) app.worker.start(app.rng(), app.bank.ids(), mask);
    app.worker.setWantedBuckets(mask);
}

void pumpPuzzles(PuzzleApp& app, PuzzleApp::Clock::time_point now, bool inPuzzleContext) {
    if (!app.loaded) return;

    if (inPuzzleContext) {
        app.session.tick(now);

        if (auto outcome = app.session.takeOutcome()) {
            Puzzle* stored = app.bank.findMutable(app.session.puzzle().id);
            if (stored && app.priorStatus == PriorResult::None) {
                app.lastResult = applyAttempt(app.profile, *stored, *outcome, app.session.elapsedSeconds(now));
                LOG_INFO("puzzle", "attempt finished: puzzle " << stored->id << ", player rating " << static_cast<int>(app.profile.rating.rating + 0.5)
                                   << ", puzzle rating " << static_cast<int>(stored->rating.rating + 0.5));
                app.priorStatus = app.profile.priorOf(stored->id);
                app.bankDirty = true;
                savePuzzleData(app);
                refreshWorker(app);
                app.lastWorkerCheck = now;
            }
        }
    }

    std::vector<Puzzle> fresh = app.worker.drain();
    for (const Puzzle& p : fresh) {
        bool added = app.bank.add(p, true);
        if (added) app.bankDirty = true;
        LOG_DEBUG("puzzle", "generated " << p.id << " rated " << static_cast<int>(p.rating.rating + 0.5) << (added ? "" : " (bank full for that bucket)"));
    }
    if (!fresh.empty() && app.worker.running()) {
        app.worker.setWantedBuckets(app.awaitingPuzzle || app.widened ? app.bank.wantedBuckets() : desiredMask(app));
    }
    if (app.worker.running() && !app.widened && app.worker.produced() == 0 && app.worker.runningSeconds() >= WIDEN_AFTER_SECONDS) {
        widenWantedRange(app);
    }
    if (!fresh.empty() && app.awaitingPuzzle && inPuzzleContext) startNextPuzzle(app, now);

    if (now - app.lastWorkerCheck >= std::chrono::seconds(1)) {
        app.lastWorkerCheck = now;
        refreshWorker(app);
    }
    if (app.bankDirty && now - app.lastBankSave > std::chrono::seconds(30)) savePuzzleData(app);
}

void resetPuzzleProgress(PuzzleApp& app) {
    app.profile.reset();
    app.lastResult.reset();
    savePuzzleData(app);
}

std::string ratingText(const glicko2::Rating& r) {
    std::ostringstream s;
    s << static_cast<int>(r.rating + 0.5) << " \u00B1 " << static_cast<int>(r.deviation + 0.5);
    if (r.provisional()) s << "  (provisional)";
    return s.str();
}

std::string sparkline(const std::vector<int>& values, size_t width) {
    static const char* blocks[8] = {"\u2581", "\u2582", "\u2583", "\u2584", "\u2585", "\u2586", "\u2587", "\u2588"};
    if (values.empty()) return "";
    size_t start = values.size() > width ? values.size() - width : 0;
    int lo = values[start], hi = values[start];
    for (size_t i = start; i < values.size(); i++) {
        lo = std::min(lo, values[i]);
        hi = std::max(hi, values[i]);
    }
    std::string out;
    for (size_t i = start; i < values.size(); i++) {
        int level = hi == lo ? 3 : (values[i] - lo) * 7 / (hi - lo);
        out += blocks[std::clamp(level, 0, 7)];
    }
    return out;
}

std::vector<std::string> generatorReport(const PuzzleApp& app) {
    std::vector<std::string> lines;
    const PuzzleWorker& w = app.worker;
    int near = unattemptedNear(app);
    int target = static_cast<int>(app.profile.targetRating() + 0.5);
    int unattemptedTotal = 0;
    for (const Puzzle& p : app.bank.all()) if (!app.profile.attempted.count(p.id)) unattemptedTotal++;

    lines.push_back("Generator details");
    if (w.running()) {
        lines.push_back("  State      Running (low priority)");
        lines.push_back("  Running    " + clockLabel(w.runningSeconds()) + "    Threads " + std::to_string(w.threadCount()));
        lines.push_back("  Games      " + std::to_string(w.gamesPlayed()));
        lines.push_back("  Scanned    " + std::to_string(w.positionsScanned()) + " positions, "
                        + std::to_string(w.candidatesFound()) + " candidates");
        std::string found = "  Found      " + std::to_string(w.produced()) + " new";
        int sec = w.runningSeconds();
        if (w.produced() > 0 && sec >= 30) {
            double perMin = static_cast<double>(w.produced()) * 60.0 / sec;
            std::ostringstream r;
            r.precision(1);
            r << std::fixed << perMin;
            found += "  (" + r.str() + "/min)";
        }
        lines.push_back(found);
        int since = w.secondsSinceLastFind();
        if (since >= 0) lines.push_back("  Last find  " + clockLabel(since) + " ago");
        lines.push_back("  Wants      ratings " + ratingRanges(w.wantedBuckets()) + (app.widened ? " (widened)" : ""));
        if (app.widened) lines.push_back("  Note       nothing found at your level yet, so any rating is accepted");
    } else if (!app.profile.backgroundGeneration) {
        lines.push_back("  State      Off");
        lines.push_back("  Note       turn it on to grow the bank while you play");
    } else if (app.bank.size() >= 60 && near >= ENOUGH_NEAR) {
        lines.push_back("  State      Idle, you have enough puzzles");
    } else {
        lines.push_back("  State      Waiting to start");
    }
    lines.push_back("  Near you   " + std::to_string(near) + " unsolved around " + std::to_string(target)
                    + " (needs " + std::to_string(ENOUGH_NEAR) + ")");
    lines.push_back("  Bank       " + std::to_string(app.bank.size()) + " total, " + std::to_string(unattemptedTotal)
                    + " not played yet");
    lines.push_back("  Works in the background from any screen.");
    return lines;
}

std::string workerStatusLine(const PuzzleApp& app) {
    std::ostringstream s;
    s << "Bank: " << app.bank.size() << " puzzles";
    if (app.worker.running()) s << "  |  generating (" << app.worker.produced() << " new)";
    return s.str();
}

std::vector<std::string> puzzleStatsLines(const PuzzleApp& app) {
    const PuzzleProfile& p = app.profile;
    std::vector<std::string> lines;
    lines.push_back("Puzzle statistics");
    lines.push_back("");
    lines.push_back("Rating      " + ratingText(p.rating));
    lines.push_back("Peak        " + std::to_string(std::max(p.peak, p.shownRating())));
    lines.push_back("Solved      " + std::to_string(p.solved) + " / " + std::to_string(p.attempts()));
    if (p.attempts() > 0) lines.push_back("Success     " + std::to_string(p.solved * 100 / p.attempts()) + "%");
    lines.push_back("Streak      " + std::to_string(p.streak) + "  (best " + std::to_string(p.bestStreak) + ")");
    if (p.attempts() > 0) lines.push_back("Avg time    " + std::to_string(p.totalSeconds / p.attempts()) + " s");
    if (!p.history.empty()) {
        lines.push_back("");
        lines.push_back("Last " + std::to_string(p.history.size()) + " ratings");
        lines.push_back(sparkline(p.history, 60));
    }

    std::vector<std::pair<int, int>> order;
    for (int i = 0; i < THEME_COUNT; i++) if (p.themeTotal[i] > 0) order.push_back({p.themeTotal[i], i});
    std::sort(order.begin(), order.end(), [](auto& a, auto& b) { return a.first > b.first; });
    if (!order.empty()) {
        lines.push_back("");
        lines.push_back("By theme (solved / played)");
        for (auto& o : order) {
            int i = o.second;
            std::string label = themeLabel(static_cast<Theme>(i));
            while (label.size() < 24) label += ' ';
            lines.push_back("  " + label + std::to_string(p.themeSolved[i]) + " / " + std::to_string(p.themeTotal[i]));
        }
    }

    lines.push_back("");
    lines.push_back("Puzzle bank by rating");
    std::vector<int> counts = app.bank.bucketCounts();
    for (int b = 0; b < BUCKET_COUNT; b++) {
        if (counts[b] == 0) continue;
        std::string range = std::to_string(MIN_PUZZLE_RATING + b * BUCKET_WIDTH) + "-" + std::to_string(MIN_PUZZLE_RATING + (b + 1) * BUCKET_WIDTH - 1);
        while (range.size() < 11) range += ' ';
        lines.push_back("  " + range + std::string(static_cast<size_t>(std::min(40, counts[b] * 40 / BUCKET_CAP)), '#') + " " + std::to_string(counts[b]));
    }
    return lines;
}

}
