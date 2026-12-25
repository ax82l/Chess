// debug_panel.cpp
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
#include "debug_panel.hpp"
#include "logger.hpp"
#include "time_control.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <sstream>

namespace chess::debug {

namespace {
    std::vector<std::string> splitFen(const std::string& fen) {
        std::vector<std::string> parts;
        std::istringstream in(fen);
        std::string word;
        while (in >> word) parts.push_back(word);
        return parts;
    }

    std::string shortId(const std::string& id, size_t width) {
        if (id.size() <= width) return id;
        return id.substr(0, width);
    }

    char levelLetter(log::Level level) {
        switch (level) {
            case log::Level::Error: return 'E';
            case log::Level::Warn:  return 'W';
            case log::Level::Info:  return 'I';
            case log::Level::Debug: return 'D';
            case log::Level::Trace: return 'T';
            default: return '?';
        }
    }

    std::string stamp(long long uptimeMs) {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "+%lld.%01llds", uptimeMs / 1000, (uptimeMs % 1000) / 100);
        return buf;
    }

    std::string engineLine(const std::string& label, const UciEngine& engine) {
        const EngineLiveInfo& live = engine.liveInfo();
        std::string line = label + " " + shortId(engine.info().id, 9) + " " + engineSessionStatusName(engine.status());
        if (engine.hasSearched()) {
            line += " d" + std::to_string(live.depth);
            if (live.nps > 0) line += " " + compactCount(live.nps) + "nps";
            if (live.hashfullPermille > 0) line += " hf" + std::to_string(live.hashfullPermille / 10) + "%";
        }
        return line;
    }

    const Board* boardFor(const AppContext&, const Board& board) { return &board; }

    size_t plyFor(const AppContext& ctx) {
        switch (ctx.state) {
            case AppState::InGame:     return ctx.history.size();
            case AppState::InAnalysis: return ctx.analysisHistory.size();
            default: return 0;
        }
    }
}

std::string fnv1aHex(const std::string& text) {
    uint64_t h = 14695981039346656037ULL;
    for (unsigned char c : text) {
        h ^= c;
        h *= 1099511628211ULL;
    }
    char buf[20];
    std::snprintf(buf, sizeof(buf), "%016llx", static_cast<unsigned long long>(h));
    return buf;
}

std::string compactCount(long long value) {
    char buf[32];
    if (value >= 1000000000LL) std::snprintf(buf, sizeof(buf), "%.1fG", value / 1e9);
    else if (value >= 1000000LL) std::snprintf(buf, sizeof(buf), "%.1fM", value / 1e6);
    else if (value >= 1000LL) std::snprintf(buf, sizeof(buf), "%.1fk", value / 1e3);
    else std::snprintf(buf, sizeof(buf), "%lld", value);
    return buf;
}

std::string clipToColumns(const std::string& text, size_t columns) {
    size_t cols = 0;
    size_t i = 0;
    while (i < text.size()) {
        unsigned char c = static_cast<unsigned char>(text[i]);
        size_t len = c < 0x80 ? 1 : (c >> 5) == 0x6 ? 2 : (c >> 4) == 0xE ? 3 : (c >> 3) == 0x1E ? 4 : 1;
        if (i + len > text.size()) len = text.size() - i;
        if (cols + 1 > columns) break;
        cols++;
        i += len;
    }
    if (i >= text.size()) return text;
    std::string out = text.substr(0, i);
    if (columns >= 1 && cols >= 1) {
        size_t cut = out.size();
        while (cut > 0 && (static_cast<unsigned char>(out[cut - 1]) & 0xC0) == 0x80) cut--;
        if (cut > 0) cut--;
        out.resize(cut);
        out += "~";
    }
    return out;
}

PanelContent buildPanel(const AppContext& ctx, const Board& board, int terminalCols, int terminalRows) {
    PanelContent pc;
    log::Logger& logger = log::Logger::instance();
    const Board* b = boardFor(ctx, board);

    std::string header = std::string("DEBUG  log:") + log::levelName(logger.level());
    header += logger.fileOpen() ? " file" : " memory";
    pc.side.push_back(header);

    std::string stateLine = "state " + appStateName(ctx.state);
    if (ctx.state == AppState::InGame) {
        stateLine += ctx.currentGameMode == GameMode::PvP ? " PvP" : ctx.currentGameMode == GameMode::PvE ? " PvE" : " EvE";
    }
    pc.side.push_back(stateLine);

    std::string counters = "ply " + std::to_string(plyFor(ctx)) + "  rev " + std::to_string(b->revision());
    if (ctx.state == AppState::InGame) counters += "  gen " + std::to_string(ctx.boardGeneration);
    pc.side.push_back(counters);

    std::string fen = b->toFEN();
    std::vector<std::string> f = splitFen(fen);
    auto field = [&](size_t i) { return i < f.size() ? f[i] : std::string("?"); };
    pc.side.push_back("stm " + field(1) + "  hm " + field(4) + "  fm " + field(5));
    pc.side.push_back("castle " + field(2) + "  ep " + field(3));
    pc.side.push_back("hash " + fnv1aHex(b->positionKey()));

    bool inCheck = b->isInCheck(b->sideToMove());
    pc.side.push_back("legal " + std::to_string(b->generateLegalMoves().size()) + "  check " + (inCheck ? "yes" : "no"));

    if (ctx.state == AppState::InGame && ctx.clock.enabled()) {
        auto now = std::chrono::steady_clock::now();
        pc.side.push_back(std::string("clock W ") + formatClockMs(ctx.clock.remainingMs(Color::WHITE, now))
                          + " B " + formatClockMs(ctx.clock.remainingMs(Color::BLACK, now))
                          + (ctx.clock.running() ? " run" : " stop"));
    }

    if (ctx.pending.active()) {
        std::string pend = std::string("pending ") + (ctx.pending.kind == PendingSearchKind::Hint ? "hint" : "eval")
                           + " #" + std::to_string(ctx.pending.serial) + (ctx.pending.stopSent ? " stop sent" : "");
        pc.side.push_back(pend);
    } else {
        pc.side.push_back("pending none");
    }

    if (ctx.gameEngineWhite) pc.side.push_back(engineLine("W", *ctx.gameEngineWhite));
    if (ctx.gameEngineBlack) pc.side.push_back(engineLine("B", *ctx.gameEngineBlack));
    if (ctx.activeEngineSession) pc.side.push_back(engineLine("H", *ctx.activeEngineSession));
    if (ctx.analysisEngineSession) pc.side.push_back(engineLine("A", *ctx.analysisEngineSession));

    const puzzle::PuzzleWorker& worker = ctx.puzzle.worker;
    if (ctx.puzzle.loaded) {
        std::string puz = "puzzle bank " + std::to_string(ctx.puzzle.bank.size());
        if (ctx.state == AppState::InPuzzle && ctx.puzzle.session.active()) puz += "  id " + ctx.puzzle.session.puzzle().id;
        pc.side.push_back(puz);
        if (worker.running()) {
            pc.side.push_back("gen " + std::to_string(worker.threadCount()) + "thr " + compactCount(static_cast<long long>(worker.gamesPlayed()))
                              + "g " + compactCount(static_cast<long long>(worker.positionsScanned())) + "pos +"
                              + std::to_string(worker.produced()));
        } else {
            pc.side.push_back("gen idle");
        }
    }

    pc.side.push_back("term " + (terminalCols > 0 ? std::to_string(terminalCols) : std::string("?")) + "x"
                      + (terminalRows > 0 ? std::to_string(terminalRows) : std::string("?")));

    size_t wideCols = terminalCols > 4 ? static_cast<size_t>(terminalCols) - 2 : 78;
    {
        const size_t firstRoom = wideCols > 4 ? wideCols - 4 : 1;
        std::string rest = fen;
        std::string prefix = "FEN ";
        while (!rest.empty()) {
            size_t take = std::min(rest.size(), firstRoom);
            if (take < rest.size()) {
                size_t space = rest.rfind(' ', take);
                if (space != std::string::npos && space > 0) take = space + 1;
            }
            pc.wide.push_back(prefix + rest.substr(0, take));
            rest.erase(0, take);
            prefix = "    ";
        }
    }

    std::vector<log::Entry> uci = logger.recent(3, "uci");
    if (!uci.empty()) {
        pc.wide.push_back("UCI");
        for (const log::Entry& e : uci) pc.wide.push_back(clipToColumns("  " + stamp(e.uptimeMs) + " " + e.text, wideCols));
    }

    size_t tail = static_cast<size_t>(std::clamp(ctx.debug.logLines, DebugState::kMinLogLines, DebugState::kMaxLogLines));
    std::vector<log::Entry> recent = logger.recent(tail);
    pc.wide.push_back("LOG (" + std::to_string(logger.totalEntries()) + " entries"
                      + (logger.droppedWrites() > 0 ? ", " + std::to_string(logger.droppedWrites()) + " not written" : "") + ")");
    if (recent.empty()) {
        pc.wide.push_back(logger.level() == log::Level::Off ? "  (logging is off - /loglevel info)" : "  (nothing logged yet)");
    }
    for (const log::Entry& e : recent) {
        std::string line = std::string("  ") + stamp(e.uptimeMs) + " " + levelLetter(e.level) + " " + e.tag + ": " + e.text;
        pc.wide.push_back(clipToColumns(line, wideCols));
    }
    return pc;
}

std::string footerLine(const AppContext& ctx, int terminalCols) {
    (void)ctx;
    log::Logger& logger = log::Logger::instance();
    std::string line = std::string("[debug] log:") + log::levelName(logger.level());
    line += logger.fileOpen() ? " -> " + logger.scrub(logger.filePath()) : " (memory only)";
    line += "  " + std::to_string(logger.totalEntries()) + " entries  /debug off";
    return clipToColumns(line, terminalCols > 4 ? static_cast<size_t>(terminalCols) - 2 : 78);
}

}
