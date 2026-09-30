// uci_engine.cpp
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
#include "uci_engine.hpp"
#include <sstream>
#include <algorithm>
#include <chrono>
#include <cstdlib>

namespace chess {

namespace {
    std::vector<std::string> splitWords(const std::string& s) {
        std::istringstream iss(s);
        std::vector<std::string> words;
        std::string w;
        while (iss >> w) words.push_back(w);
        return words;
    }

    bool isUciKeyword(const std::string& w) {
        return w == "name" || w == "type" || w == "default" || w == "min" || w == "max" || w == "var";
    }

    UciOptionSpec parseOptionLine(const std::string& line) {
        UciOptionSpec spec;
        std::vector<std::string> words = splitWords(line);
        size_t i = 1;
        while (i < words.size()) {
            std::string keyword = words[i++];
            std::string value;
            while (i < words.size() && !isUciKeyword(words[i])) {
                if (!value.empty()) value += " ";
                value += words[i];
                i++;
            }
            if (keyword == "name") {
                spec.name = value;
            } else if (keyword == "type") {
                if (value == "check") spec.type = UciOptionType::Check;
                else if (value == "spin") spec.type = UciOptionType::Spin;
                else if (value == "combo") spec.type = UciOptionType::Combo;
                else if (value == "button") spec.type = UciOptionType::Button;
                else spec.type = UciOptionType::String;
            } else if (keyword == "default") {
                spec.defaultValue = value;
            } else if (keyword == "min") {
                spec.min = std::strtol(value.c_str(), nullptr, 10);
            } else if (keyword == "max") {
                spec.max = std::strtol(value.c_str(), nullptr, 10);
            } else if (keyword == "var") {
                spec.comboVars.push_back(value);
            }
        }
        return spec;
    }

    bool parseIdLine(const std::string& line, std::string& outName, std::string& outAuthor) {
        std::vector<std::string> words = splitWords(line);
        if (words.size() < 2 || words[0] != "id") return false;
        std::string rest;
        for (size_t i = 2; i < words.size(); i++) { if (!rest.empty()) rest += " "; rest += words[i]; }
        if (words[1] == "name") { outName = rest; return true; }
        if (words[1] == "author") { outAuthor = rest; return true; }
        return false;
    }
}

bool UciEngine::connect(int handshakeTimeoutMs) {
    status_ = EngineSessionStatus::Handshaking;
    if (!proc_.start(info_.path)) {
        status_ = EngineSessionStatus::Error;
        lastError_ = "Couldn't launch '" + info_.path + "': " + proc_.lastError();
        return false;
    }
    if (!sendLine("uci")) {
        status_ = EngineSessionStatus::Error;
        lastError_ = "Engine process exited immediately after launch.";
        return false;
    }

    auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(handshakeTimeoutMs);
    for (;;) {
        int remaining = static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(
            deadline - std::chrono::steady_clock::now()).count());
        if (remaining <= 0) {
            status_ = EngineSessionStatus::Error;
            lastError_ = "Engine did not send 'uciok' in time (handshake timed out).";
            proc_.terminate();
            return false;
        }
        auto line = proc_.readLine(remaining);
        if (!line) {
            if (proc_.hasExited()) {
                status_ = EngineSessionStatus::Error;
                lastError_ = "Engine process exited during the 'uci' handshake.";
                return false;
            }
            continue;
        }
        const std::string& l = *line;
        if (l == "uciok") break;
        std::string n, a;
        if (parseIdLine(l, n, a)) {
            if (!n.empty()) info_.displayName = n;
            if (!a.empty()) info_.author = a;
        } else if (l.rfind("option ", 0) == 0) {
            info_.options.push_back(parseOptionLine(l));
        }
    }

    info_.queried = true;
    status_ = EngineSessionStatus::Ready;
    return true;
}

bool UciEngine::sendLine(const std::string& line) {
    if (!proc_.writeLine(line)) {
        status_ = EngineSessionStatus::Disconnected;
        lastError_ = "Lost connection to the engine (broken pipe).";
        return false;
    }
    return true;
}

std::string UciEngine::name() const {
    return info_.displayName.empty() ? info_.id : info_.displayName;
}

void UciEngine::setOption(const std::string& optName, const std::string& value) {
    bool isButton = false;
    for (const auto& spec : info_.options) {
        if (spec.name == optName && spec.type == UciOptionType::Button) { isButton = true; break; }
    }
    if (isButton) sendLine("setoption name " + optName);
    else sendLine("setoption name " + optName + " value " + value);
}

void UciEngine::setPosition(const std::string& fen) {
    positionFen_ = fen;
}

void UciEngine::parseInfoLine(const std::string& line) {
    std::vector<std::string> words = splitWords(line);
    if (infoStale_) { infoFields_.clear(); infoStale_ = false; }

    auto upsert = [&](const std::string& key, const std::string& value) {
        for (auto& field : infoFields_) {
            if (field.first == key) { field.second = value; return; }
        }
        infoFields_.emplace_back(key, value);
    };

    for (size_t i = 1; i < words.size(); i++) {
        const std::string& w = words[i];
        bool hasNext = i + 1 < words.size();
        if (w == "pv" || w == "string" || w == "refutation" || w == "currline") break;
        if (w == "score" && hasNext) {
            std::string kind = words[++i];
            if (kind == "cp" && i + 1 < words.size()) {
                liveInfo_.scoreCp = std::atof(words[++i].c_str()) / 100.0;
                liveInfo_.scoreMate.reset();
            } else if (kind == "mate" && i + 1 < words.size()) {
                liveInfo_.scoreMate = std::atoi(words[++i].c_str());
                liveInfo_.scoreCp.reset();
            }
            continue;
        }
        if (w == "lowerbound" || w == "upperbound" || w == "multipv" || w == "currmovenumber") {
            if (w == "multipv" && hasNext) i++;
            if (w == "currmovenumber" && hasNext) i++;
            continue;
        }
        if (!hasNext) break;
        const std::string& value = words[++i];
        if (w == "depth") liveInfo_.depth = std::atoi(value.c_str());
        else if (w == "seldepth") liveInfo_.selDepth = std::atoi(value.c_str());
        else if (w == "nodes") liveInfo_.nodes = std::atoll(value.c_str());
        else if (w == "nps") liveInfo_.nps = std::atoll(value.c_str());
        else if (w == "hashfull") liveInfo_.hashfullPermille = std::atoi(value.c_str());
        else if (w == "time") {
            liveInfo_.timeSeconds = std::atof(value.c_str()) / 1000.0;
            engineReportedMs_ = std::atoll(value.c_str());
            engineReportedAt_ = std::chrono::steady_clock::now();
        }
        upsert(w, value);
    }
}

void UciEngine::startSearch(const SearchLimits& limits) {
    if (status_ != EngineSessionStatus::Ready) return;
    liveInfo_ = EngineLiveInfo{};
    infoStale_ = true;
    sendLine("position fen " + positionFen_);

    std::ostringstream go;
    go << "go";
    if (limits.useClock) {
        go << " wtime " << limits.whiteTimeMs << " btime " << limits.blackTimeMs;
        if (limits.whiteIncMs > 0 || limits.blackIncMs > 0) {
            go << " winc " << limits.whiteIncMs << " binc " << limits.blackIncMs;
        }
    }
    if (limits.depth > 0) go << " depth " << limits.depth;
    if (limits.nodes > 0) go << " nodes " << limits.nodes;
    if (limits.movetimeMs > 0) go << " movetime " << limits.movetimeMs;
    if (!limits.useClock && limits.depth <= 0 && limits.nodes <= 0 && limits.movetimeMs <= 0) go << " infinite";
    sendLine(go.str());
    status_ = EngineSessionStatus::Searching;

    searchStarted_ = true;
    searchOpen_ = true;
    stopSent_ = false;
    searchStart_ = std::chrono::steady_clock::now();
    searchEnd_ = searchStart_;
    engineReportedMs_ = 0;
    engineReportedAt_ = searchStart_;
}

std::optional<EngineResult> UciEngine::pollSearch(int timeoutMs) {
    if (status_ != EngineSessionStatus::Searching) return std::nullopt;
    for (;;) {
        auto line = proc_.readLine(timeoutMs);
        if (!line) {
            if (proc_.hasExited()) {
                closeSearchTimer();
                status_ = EngineSessionStatus::Disconnected;
                lastError_ = "Engine exited mid-search.";
                return EngineResult{};
            }
            return std::nullopt;
        }
        if (line->rfind("info ", 0) == 0) { parseInfoLine(*line); timeoutMs = 0; continue; }
        if (line->rfind("bestmove", 0) == 0) {
            EngineResult result;
            std::vector<std::string> words = splitWords(*line);
            if (words.size() >= 2) result.bestMoveUci = words[1];
            result.scoreCp = liveInfo_.scoreCp;
            result.scoreMate = liveInfo_.scoreMate;
            result.depthReached = liveInfo_.depth;
            closeSearchTimer();
            status_ = EngineSessionStatus::Ready;
            return result;
        }
        timeoutMs = 0;
    }
}

void UciEngine::stopSearch() {
    if (status_ != EngineSessionStatus::Searching || stopSent_) return;
    stopSent_ = true;
    sendLine("stop");
}

void UciEngine::closeSearchTimer() {
    if (!searchOpen_) return;
    searchEnd_ = std::chrono::steady_clock::now();
    searchOpen_ = false;
}

UciEngine::SteadyPoint UciEngine::searchClockEnd() const {
    return searchOpen_ ? std::chrono::steady_clock::now() : searchEnd_;
}

long long UciEngine::uiElapsedMs() const {
    if (!searchStarted_) return 0;
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(searchClockEnd() - searchStart_).count();
    return std::max(0LL, static_cast<long long>(elapsed));
}

long long UciEngine::hybridElapsedMs() const {
    if (!searchStarted_) return 0;
    auto sinceReport = std::chrono::duration_cast<std::chrono::milliseconds>(searchClockEnd() - engineReportedAt_).count();
    return std::max(0LL, engineReportedMs_ + static_cast<long long>(sinceReport));
}

EngineResult UciEngine::search(const SearchLimits& requested) {
    SearchLimits limits = requested;
    if (limits.depth <= 0 && limits.nodes <= 0 && limits.movetimeMs <= 0) limits.movetimeMs = 5000;
    startSearch(limits);
    for (;;) {
        auto result = pollSearch(-1);
        if (result) return *result;
    }
}

std::vector<std::string> UciEngine::sendRawAndCollect(const std::string& line, int windowMs) {
    std::vector<std::string> collected;
    if (!sendLine(line)) return collected;
    for (;;) {
        auto reply = proc_.readLine(windowMs);
        if (!reply) break;
        collected.push_back(*reply);
    }
    return collected;
}

void UciEngine::quit() {
    if (status_ == EngineSessionStatus::Disconnected || status_ == EngineSessionStatus::NotStarted) return;
    closeSearchTimer();
    sendLine("quit");
    proc_.terminate();
    status_ = EngineSessionStatus::Disconnected;
}

bool UciEngine::alive() {
    if (status_ == EngineSessionStatus::Disconnected || status_ == EngineSessionStatus::Error) return false;
    if (proc_.hasExited()) {
        closeSearchTimer();
        status_ = EngineSessionStatus::Disconnected;
        lastError_ = "Engine process is no longer running.";
        return false;
    }
    return true;
}

}
