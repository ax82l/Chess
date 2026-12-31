// puzzles.hpp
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
#include <random>
#include "puzzle_bank.hpp"
#include "puzzle_profile.hpp"
#include "puzzle_session.hpp"
#include "puzzle_worker.hpp"
namespace pz = chess::puzzle;
struct Puzzles {
    pz::PuzzleBank bank; pz::PuzzleProfile profile; pz::PuzzleSession session;
    std::mt19937_64 rng{std::random_device{}()};
    std::string bankPath, profilePath; bool on = false; pz::PuzzleWorker worker;
    std::atomic<bool> ready{false};   // set after the background load; nothing touches the data before it
    uint64_t mask() const { return profile.themeFilter >= 0 ? pz::themeBit(static_cast<pz::Theme>(profile.themeFilter)) : 0; }
    void save() { if (!ready) return; pz::saveProfile(profile, profilePath); bank.saveFile(bankPath); }
    void collect() {
        if (!ready) return;
        auto fresh = worker.drain();
        for (const auto& p : fresh) bank.add(p, true);
        if (!fresh.empty()) bank.saveFile(bankPath);
    }
    void generate(bool enable) {
        if (!ready) return;
        if (enable && !worker.running()) worker.start(rng(), bank.ids(), bank.wantedBuckets(), 1);
        else if (!enable) { collect(); worker.stop(); }
    }
    void open(const std::string& dir, const std::string& seed) {
        if (ready) return;
        bankPath = dir + "/bank.txt"; profilePath = dir + "/profile.txt";
        bank.clear(); bank.loadFile(seed, false); bank.loadFile(bankPath, true);
        pz::loadProfile(profile, profilePath);
        ready = true;
    }
    void finish() {
        if (!ready) return;
        auto outcome = session.takeOutcome();
        if (!outcome) return;
        if (pz::Puzzle* p = bank.findMutable(session.puzzle().id)) {
            pz::applyAttempt(profile, *p, *outcome, session.elapsedSeconds(std::chrono::steady_clock::now()));
            pz::saveProfile(profile, profilePath); bank.saveFile(bankPath);
        }
    }
    // Skipping or leaving an unfinished puzzle counts as a failure
    void abandon() {
        if (on && session.active() && !session.finished() && session.phase() == pz::PuzzlePhase::Solving
            && !session.hasOutcome() && !session.locked()) session.forfeit();
        finish();
    }
    void leave() { abandon(); on = false; }
    bool next() {
        if (!ready) return false;
        abandon();
        pz::PuzzleQuery q; q.targetRating = profile.targetRating(); q.exclude = &profile.recent;
        q.attempted = &profile.attempted; q.requiredThemes = mask();
        const pz::Puzzle* p = nullptr;
        for (q.window = 100; !p && q.window <= 3200; q.window *= 2) p = bank.pick(q, rng);
        if (!p || !session.start(*p, std::chrono::steady_clock::now())) return false;
        session.setLocked(profile.priorOf(p->id) == pz::PriorResult::Failed);
        pz::rememberPuzzle(profile, p->id);
        return on = true;
    }
    std::string status() {
        collect(); session.tick(std::chrono::steady_clock::now()); finish();
        std::string s = "Rating " + std::to_string(profile.shownRating()) + "  |  Streak " + std::to_string(profile.streak);
        s += session.solver() == chess::Color::WHITE ? "\nYou play White" : "\nYou play Black";
        if (session.locked()) s += "  (already failed - not rated)";
        if (session.finished()) s += session.failed() ? "\nFailed" : "\nSolved";
        else if (session.phase() == pz::PuzzlePhase::Starting) s += "\nGet ready...";
        else if (session.failed()) s += "\nWrong, try again";
        if (auto h = session.hintFrom()) {
            s += "\nHint: " + chess::squareToString(*h);
            if (auto t = session.hintTo()) s += " -> " + chess::squareToString(*t);
        }
        return s;
    }
};
