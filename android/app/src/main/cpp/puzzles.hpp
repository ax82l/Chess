#pragma once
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
    uint64_t mask() const { return profile.themeFilter >= 0 ? pz::themeBit(static_cast<pz::Theme>(profile.themeFilter)) : 0; }
    void save() { pz::saveProfile(profile, profilePath); bank.saveFile(bankPath); }
    void collect() {
        auto fresh = worker.drain();
        for (const auto& p : fresh) bank.add(p, true);
        if (!fresh.empty()) bank.saveFile(bankPath);
    }
    void generate(bool enable) {
        if (enable && !worker.running()) worker.start(rng(), bank.ids(), bank.wantedBuckets(), 1);
        else if (!enable) { collect(); worker.stop(); }
    }
    void open(const std::string& dir, const std::string& seed) {
        bankPath = dir + "/bank.txt"; profilePath = dir + "/profile.txt";
        bank.clear(); bank.loadFile(seed, false); bank.loadFile(bankPath, true);
        pz::loadProfile(profile, profilePath);
    }
    void finish() {
        auto outcome = session.takeOutcome();
        if (!outcome) return;
        if (pz::Puzzle* p = bank.findMutable(session.puzzle().id)) {
            pz::applyAttempt(profile, *p, *outcome, session.elapsedSeconds(std::chrono::steady_clock::now()));
            pz::saveProfile(profile, profilePath); bank.saveFile(bankPath);
        }
    }
    bool next() {
        finish();
        pz::PuzzleQuery q; q.targetRating = profile.targetRating(); q.exclude = &profile.recent; q.requiredThemes = mask();
        const pz::Puzzle* p = nullptr;
        for (q.window = 100; !p && q.window <= 3200; q.window *= 2) p = bank.pick(q, rng);
        if (!p || !session.start(*p, std::chrono::steady_clock::now())) return false;
        pz::rememberPuzzle(profile, p->id);
        return on = true;
    }
    std::string status() {
        collect(); session.tick(std::chrono::steady_clock::now()); finish();
        std::string s = "تقييمك " + std::to_string(profile.shownRating()) + "  •  السلسلة " + std::to_string(profile.streak);
        s += session.solver() == chess::Color::WHITE ? "\nدور الأبيض" : "\nدور الأسود";
        if (session.finished()) s += session.failed() ? "  —  انتهى" : "  —  صح ✅";
        else if (session.failed()) s += "  —  خطأ، حاول مرة ثانية";
        if (auto h = session.hintFrom()) s += "\nتلميح: " + chess::squareToString(*h);
        return s;
    }
};
