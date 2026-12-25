// engine_interface.hpp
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
#include <cstdint>
#include <string>
#include <optional>

namespace chess {

struct EngineResult {
    std::string bestMoveUci;
    std::optional<double> scoreCp;
    std::optional<int> scoreMate;
    int depthReached = 0;
};

struct SearchLimits {
    int depth = 0;
    int movetimeMs = 0;
    int64_t nodes = 0;
    int hardTimeoutMs = 0;

    bool useClock = false;
    int64_t whiteTimeMs = 0;
    int64_t blackTimeMs = 0;
    int64_t whiteIncMs = 0;
    int64_t blackIncMs = 0;
};

inline int searchHardTimeoutMs(const SearchLimits& limits) {
    if (limits.hardTimeoutMs > 0) return limits.hardTimeoutMs;
    if (limits.movetimeMs > 0) return limits.movetimeMs + 10000;
    return 120000;
}

class IChessEngine {
public:
    virtual ~IChessEngine() = default;

    virtual std::string name() const = 0;

    virtual void setOption(const std::string& name, const std::string& value) = 0;

    virtual void setPosition(const std::string& fen) = 0;

    virtual EngineResult search(const SearchLimits& limits) = 0;
};

}
