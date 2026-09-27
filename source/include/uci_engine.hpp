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
// One live connection to a UCI engine subprocess. Implements IChessEngine
// for the "give me a move" use case (used later by PvE/EvE and hints), and
// separately exposes raw passthrough for /sendraw plus the live
// depth/nodes/eval info the "Show engine info" panel will read from.
//
// Two very different code paths on purpose: search() only ever sees
// bestmove/info the way this app expects them, while sendRawAndCollect()
// forwards whatever the user typed completely unmodified and hands back
// whatever comes back completely unmodified — that's what makes /sendraw
// a real raw passthrough instead of a filtered one.
#pragma once
#include "engine_interface.hpp"
#include "engine_types.hpp"
#include "process_pipe.hpp"
#include <optional>
#include <cstdint>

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

// Refreshed as "info" lines arrive during search() — what the ENGINE INFO
// panel (PvE/EvE, once wired up) will display.
struct EngineLiveInfo {
    int depth = 0;
    int selDepth = 0;
    std::optional<double> scoreCp;   // pawns, from the side-to-move's view
    std::optional<int> scoreMate;    // moves to mate, if given instead of a cp score
    double timeSeconds = 0.0;
    int64_t nodes = 0;
    int64_t nps = 0;
    int hashfullPermille = 0; // 0-1000 straight from UCI's "hashfull"
};

class UciEngine : public IChessEngine {
public:
    explicit UciEngine(EngineInfo info) : info_(std::move(info)) {}

    // Spawns the process and performs the "uci" handshake: records id
    // name/author and every "option ..." line into info_.options, then
    // waits for "uciok". Returns false on spawn failure or a handshake
    // that never completes in time — check lastError() for which.
    bool connect(int handshakeTimeoutMs = 4000);

    EngineSessionStatus status() const { return status_; }
    std::string lastError() const { return lastError_; }
    const EngineInfo& info() const { return info_; }
    const EngineLiveInfo& liveInfo() const { return liveInfo_; }

    // --- IChessEngine ---
    std::string name() const override;
    void setOption(const std::string& optName, const std::string& value) override;
    void setPosition(const std::string& fen) override;
    EngineResult search(const SearchLimits& limits) override;

    // Sends `line` to the engine exactly as given, then collects every
    // line the engine sends back within `windowMs` of going quiet (a gap
    // with no new output means it's done replying for now). Every line
    // returned here is raw engine output — nothing is parsed or hidden.
    std::vector<std::string> sendRawAndCollect(const std::string& line, int windowMs = 500);

    // Sends "quit" and gives the process a moment to exit on its own
    // before force-terminating it.
    void quit();

    // Polls the underlying process; flips status_ to Disconnected (and
    // returns false) the moment it's found gone, however that happened
    // (crash, /sendraw quit, killed externally, ...).
    bool alive();

private:
    EngineInfo info_;
    ChildProcess proc_;
    EngineSessionStatus status_ = EngineSessionStatus::NotStarted;
    std::string lastError_;
    std::string positionFen_;
    EngineLiveInfo liveInfo_;

    bool sendLine(const std::string& line);
    void parseInfoLine(const std::string& line);
};

} // namespace chess
