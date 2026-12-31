// uci_engine.hpp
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
#include "engine_interface.hpp"
#include "engine_types.hpp"
#include "process_pipe.hpp"
#include <chrono>
#include <optional>
#include <cstdint>
#include <utility>
#include <vector>

namespace chess {

enum class EngineSessionStatus { NotStarted, Handshaking, Ready, Searching, Disconnected, Error };

inline std::string engineSessionStatusName(EngineSessionStatus s) {
    switch (s) {
        case EngineSessionStatus::NotStarted:  return "Not started";
        case EngineSessionStatus::Handshaking: return "Connecting";
        case EngineSessionStatus::Ready:       return "Ready";
        case EngineSessionStatus::Searching:   return "Searching";
        case EngineSessionStatus::Disconnected:return "Disconnected";
        case EngineSessionStatus::Error:       return "Error";
    }
    return "Unknown";
}

struct EngineLiveInfo {
    int depth = 0;
    int selDepth = 0;
    std::optional<double> scoreCp;
    std::optional<int> scoreMate;
    double timeSeconds = 0.0;
    int64_t nodes = 0;
    int64_t nps = 0;
    int hashfullPermille = 0;
};

class UciEngine : public IChessEngine {
public:
    explicit UciEngine(EngineInfo info) : info_(std::move(info)) {}

    bool connect(int handshakeTimeoutMs = 4000);

    EngineSessionStatus status() const { return status_; }
    std::string lastError() const { return lastError_; }
    const EngineInfo& info() const { return info_; }
    const EngineLiveInfo& liveInfo() const { return liveInfo_; }

    std::string name() const override;
    void setOption(const std::string& optName, const std::string& value) override;
    void setPosition(const std::string& fen) override;
    void setPositionWithMoves(const std::string& startFen, const std::vector<std::string>& uciMoves);
    void markNewGame() { newGamePending_ = true; }
    bool syncReady(int timeoutMs = 3000);

    EngineResult search(const SearchLimits& limits) override;

    void startSearch(const SearchLimits& limits);
    bool isSearching() const { return status_ == EngineSessionStatus::Searching; }

    std::optional<EngineResult> pollSearch(int timeoutMs = 0);

    std::vector<std::string> sendRawAndCollect(const std::string& line, int windowMs = 500);

    void quit();

    bool alive();

    void stopSearch();
    void abandonSearch();
    uint64_t searchSerial() const { return searchSerial_; }
    const std::vector<std::pair<std::string, std::string>>& infoFields() const { return infoFields_; }

    bool hasSearched() const { return searchStarted_; }
    long long uiElapsedMs() const;
    long long hybridElapsedMs() const;

private:
    void flushOptions();

    std::vector<std::pair<std::string, std::string>> queuedOptions_;
    EngineInfo info_;
    ChildProcess proc_;
    EngineSessionStatus status_ = EngineSessionStatus::NotStarted;
    std::string lastError_;
    std::string positionCommand_;
    bool needsSync_ = false;
    bool newGamePending_ = true;
    int staleBestmoves_ = 0;
    uint64_t searchSerial_ = 0;
    EngineLiveInfo liveInfo_;
    std::vector<std::pair<std::string, std::string>> infoFields_;
    bool infoStale_ = false;
    std::chrono::steady_clock::time_point lastInfoLogAt_{};
    int suppressedInfo_ = 0;

    using SteadyPoint = std::chrono::steady_clock::time_point;
    bool searchStarted_ = false;
    bool searchOpen_ = false;
    bool stopSent_ = false;
    SteadyPoint searchStart_{};
    SteadyPoint searchEnd_{};
    long long engineReportedMs_ = 0;
    SteadyPoint engineReportedAt_{};

    bool sendLine(const std::string& line);
    std::optional<std::string> recvLine(int timeoutMs);
    void parseInfoLine(const std::string& line);
    void closeSearchTimer();
    SteadyPoint searchClockEnd() const;
};

}
