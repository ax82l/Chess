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
#include "logger.hpp"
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
    info_.options.clear();
    staleBestmoves_ = 0;
    needsSync_ = false;
    newGamePending_ = true;
    if (!proc_.start(info_.path)) {
        status_ = EngineSessionStatus::Error;
        lastError_ = "Couldn't launch '" + info_.path + "': " + proc_.lastError();
        LOG_WARN("uci", info_.id << ": " << lastError_);
        return false;
    }
    if (!sendLine("uci")) {
        status_ = EngineSessionStatus::Error;
        lastError_ = "Engine process exited immediately after launch.";
        LOG_WARN("uci", info_.id << ": " << lastError_);
        return false;
    }

    auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(handshakeTimeoutMs);
    for (;;) {
        int remaining = static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(
            deadline - std::chrono::steady_clock::now()).count());
        if (remaining <= 0) {
            status_ = EngineSessionStatus::Error;
            lastError_ = "Engine did not send 'uciok' in time (handshake timed out).";
            LOG_WARN("uci", info_.id << ": " << lastError_);
            proc_.terminate();
            return false;
        }
        auto line = recvLine(remaining);
        if (!line) {
            if (proc_.hasExited()) {
                status_ = EngineSessionStatus::Error;
                lastError_ = "Engine process exited during the 'uci' handshake.";
                LOG_WARN("uci", info_.id << ": " << lastError_);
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
    LOG_INFO("uci", info_.id << ": handshake done, " << info_.options.size() << " options, name='" << info_.displayName << "'");
    return true;
}

namespace {
    log::Level txLevel(const std::string& line) {
        std::string word = line.substr(0, line.find(' '));
        if (word == "go" || word == "stop" || word == "quit" || word == "uci") return log::Level::Info;
        if (word == "position" || word == "setoption" || word == "isready" || word == "ucinewgame") return log::Level::Debug;
        return log::Level::Trace;
    }
}

std::optional<std::string> UciEngine::recvLine(int timeoutMs) {
    std::optional<std::string> line = proc_.readLine(timeoutMs);
    if (!line) return line;
    const std::string& l = *line;
    log::Logger& logger = log::Logger::instance();
    if (!logger.enabled(log::Level::Debug)) {
        if (l.rfind("bestmove", 0) == 0) LOG_INFO("uci", info_.id << " < " << l);
        return line;
    }
    std::string word = l.substr(0, l.find(' '));
    if (word == "bestmove") {
        if (suppressedInfo_ > 0 && logger.enabled(log::Level::Trace)) {
            LOG_TRACE("uci", info_.id << " < (" << suppressedInfo_ << " info lines skipped)");
        }
        suppressedInfo_ = 0;
        LOG_INFO("uci", info_.id << " < " << l);
    } else if (word == "info") {
        if (!logger.enabled(log::Level::Trace)) return line;
        auto now = std::chrono::steady_clock::now();
        if (now - lastInfoLogAt_ < std::chrono::milliseconds(250)) { suppressedInfo_++; return line; }
        lastInfoLogAt_ = now;
        if (suppressedInfo_ > 0) {
            LOG_TRACE("uci", info_.id << " < (" << suppressedInfo_ << " info lines skipped)");
            suppressedInfo_ = 0;
        }
        LOG_TRACE("uci", info_.id << " < " << l);
    } else if (word == "id" || word == "option") {
        LOG_TRACE("uci", info_.id << " < " << l);
    } else {
        LOG_DEBUG("uci", info_.id << " < " << l);
    }
    return line;
}

bool UciEngine::sendLine(const std::string& line) {
    CHESS_LOG(txLevel(line), "uci", info_.id << " > " << line);
    if (!proc_.writeLine(line)) {
        status_ = EngineSessionStatus::Disconnected;
        lastError_ = "Lost connection to the engine (broken pipe).";
        LOG_WARN("uci", info_.id << ": " << lastError_);
        return false;
    }
    return true;
}

std::string UciEngine::name() const {
    return info_.displayName.empty() ? info_.id : info_.displayName;
}

void UciEngine::flushOptions() {
    std::vector<std::pair<std::string, std::string>> queued;
    queued.swap(queuedOptions_);
    for (const auto& [name, value] : queued) setOption(name, value);
}

void UciEngine::setOption(const std::string& optName, const std::string& value) {
    if (status_ == EngineSessionStatus::Searching) {
        queuedOptions_.emplace_back(optName, value);
        return;
    }
    bool isButton = false;
    for (const auto& spec : info_.options) {
        if (spec.name == optName && spec.type == UciOptionType::Button) { isButton = true; break; }
    }
    if (isButton) sendLine("setoption name " + optName);
    else sendLine("setoption name " + optName + " value " + value);
    needsSync_ = true;
}

void UciEngine::setPosition(const std::string& fen) {
    positionCommand_ = "position fen " + fen;
}

void UciEngine::setPositionWithMoves(const std::string& startFen, const std::vector<std::string>& uciMoves) {
    std::string command = "position fen " + startFen;
    if (!uciMoves.empty()) {
        command += " moves";
        for (const std::string& move : uciMoves) command += " " + move;
    }
    positionCommand_ = command;
}

bool UciEngine::syncReady(int timeoutMs) {
    if (status_ != EngineSessionStatus::Ready) return false;
    if (!sendLine("isready")) return false;
    auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    for (;;) {
        int remaining = static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(
            deadline - std::chrono::steady_clock::now()).count());
        if (remaining <= 0) {
            status_ = EngineSessionStatus::Error;
            lastError_ = "Engine did not answer 'isready' in time.";
            LOG_WARN("uci", info_.id << ": " << lastError_);
            return false;
        }
        auto line = recvLine(remaining);
        if (!line) {
            if (proc_.hasExited()) {
                status_ = EngineSessionStatus::Disconnected;
                lastError_ = "Engine exited while syncing.";
                LOG_WARN("uci", info_.id << ": " << lastError_);
                return false;
            }
            continue;
        }
        if (*line == "readyok") { needsSync_ = false; return true; }
        if (line->rfind("bestmove", 0) == 0 && staleBestmoves_ > 0) { staleBestmoves_--; LOG_INFO("uci", info_.id << ": discarded a stale bestmove (" << staleBestmoves_ << " still expected)"); }
    }
}

void UciEngine::parseInfoLine(const std::string& line) {
    std::vector<std::string> words = splitWords(line);
    for (size_t i = 1; i + 1 < words.size(); i++) {
        if (words[i] == "pv" || words[i] == "string") break;
        if (words[i] == "multipv" && words[i + 1] != "1") return;
    }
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
        if (w == "wdl") {
            if (i + 3 >= words.size()) break;
            upsert("wdl", words[i + 1] + "/" + words[i + 2] + "/" + words[i + 3]);
            i += 3;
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
    if (newGamePending_) {
        newGamePending_ = false;
        if (!sendLine("ucinewgame")) return;
        needsSync_ = true;
    }
    if (needsSync_ && !syncReady()) return;
    liveInfo_ = EngineLiveInfo{};
    infoStale_ = true;
    if (!sendLine(positionCommand_.empty() ? std::string("position startpos") : positionCommand_)) return;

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
    if (!sendLine(go.str())) return;
    status_ = EngineSessionStatus::Searching;
    searchSerial_++;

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
        auto line = recvLine(timeoutMs);
        if (!line) {
            if (proc_.hasExited()) {
                closeSearchTimer();
                status_ = EngineSessionStatus::Disconnected;
                lastError_ = "Engine exited mid-search.";
                LOG_WARN("uci", info_.id << ": " << lastError_);
                return EngineResult{};
            }
            return std::nullopt;
        }
        if (line->rfind("info ", 0) == 0) {
            if (staleBestmoves_ == 0) parseInfoLine(*line);
            timeoutMs = 0;
            continue;
        }
        if (line->rfind("bestmove", 0) == 0) {
            if (staleBestmoves_ > 0) { { staleBestmoves_--; LOG_INFO("uci", info_.id << ": discarded a stale bestmove (" << staleBestmoves_ << " still expected)"); } timeoutMs = 0; continue; }
            EngineResult result;
            std::vector<std::string> words = splitWords(*line);
            if (words.size() >= 2) result.bestMoveUci = words[1];
            result.scoreCp = liveInfo_.scoreCp;
            result.scoreMate = liveInfo_.scoreMate;
            result.depthReached = liveInfo_.depth;
            closeSearchTimer();
            status_ = EngineSessionStatus::Ready;
            flushOptions();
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

void UciEngine::abandonSearch() {
    if (status_ != EngineSessionStatus::Searching) return;
    if (!stopSent_) {
        stopSent_ = true;
        sendLine("stop");
    }
    closeSearchTimer();
    if (status_ == EngineSessionStatus::Searching) {
        staleBestmoves_++;
        LOG_INFO("uci", info_.id << ": search abandoned, " << staleBestmoves_ << " stale bestmove(s) will be discarded");
        status_ = EngineSessionStatus::Ready;
        flushOptions();
    }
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
    if (status_ != EngineSessionStatus::Ready) return EngineResult{};
    SearchLimits limits = requested;
    if (limits.depth <= 0 && limits.nodes <= 0 && limits.movetimeMs <= 0) limits.movetimeMs = 5000;
    int hardMs = searchHardTimeoutMs(limits);
    startSearch(limits);
    if (status_ != EngineSessionStatus::Searching) return EngineResult{};

    auto stopAt = std::chrono::steady_clock::now() + std::chrono::milliseconds(hardMs);
    bool stopped = false;
    std::chrono::steady_clock::time_point giveUpAt{};
    for (;;) {
        auto result = pollSearch(50);
        if (result) return *result;
        if (status_ != EngineSessionStatus::Searching) return EngineResult{};
        auto now = std::chrono::steady_clock::now();
        if (!stopped && now >= stopAt) {
            stopSearch();
            stopped = true;
            giveUpAt = now + std::chrono::milliseconds(2000);
        } else if (stopped && now >= giveUpAt) {
            abandonSearch();
            lastError_ = "Engine did not answer 'stop' in time.";
            LOG_WARN("uci", info_.id << ": " << lastError_);
            return EngineResult{};
        }
    }
}

std::vector<std::string> UciEngine::sendRawAndCollect(const std::string& line, int windowMs) {
    std::vector<std::string> collected;
    if (!sendLine(line)) return collected;
    constexpr size_t kMaxLines = 500;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(windowMs * 6);
    const bool search = line == "go" || line.rfind("go ", 0) == 0;
    bool finished = false, truncated = false;
    while (std::chrono::steady_clock::now() < deadline) {
        auto reply = recvLine(windowMs);
        if (!reply) break;
        if (reply->rfind("bestmove", 0) == 0) {
            finished = true;
            if (staleBestmoves_ > 0) staleBestmoves_--;
        }
        if (collected.size() < kMaxLines) collected.push_back(*reply);
        else truncated = true;
    }
    if (search && !finished && sendLine("stop")) {
        const auto giveUp = std::chrono::steady_clock::now() + std::chrono::seconds(2);
        while (!finished && std::chrono::steady_clock::now() < giveUp) {
            auto reply = recvLine(windowMs);
            if (!reply) continue;
            if (reply->rfind("bestmove", 0) == 0) {
                finished = true;
                collected.push_back(*reply);
            }
        }
        if (!finished) staleBestmoves_++;
    }
    if (truncated) collected.push_back("[output truncated]");
    needsSync_ = true;
    return collected;
}

void UciEngine::quit() {
    if (status_ == EngineSessionStatus::Disconnected || status_ == EngineSessionStatus::NotStarted) return;
    closeSearchTimer();
    LOG_INFO("uci", info_.id << ": quitting");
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
        LOG_WARN("uci", info_.id << ": " << lastError_);
        return false;
    }
    return true;
}

}
