// builtin_engine.hpp
// Chess by ax82l
// A deliberately tiny built-in engine: picks a random legal move.
// Its only real purpose right now is to prove that IChessEngine works end
// to end. Swap in real search (minimax/alpha-beta + evaluation) later
// without touching anything that uses IChessEngine.
#pragma once
#include "engine_interface.hpp"
#include "board.hpp"

namespace chess {

class BuiltinEngine : public IChessEngine {
public:
    std::string name() const override { return "Built-in Random-Move Engine (placeholder)"; }

    void setOption(const std::string& /*name*/, const std::string& /*value*/) override {
        // No tunable options yet — placeholder for Hash/Threads/etc. later.
    }

    void setPosition(const std::string& fen) override {
        board_.loadFEN(fen);
    }

    EngineResult search(const SearchLimits& /*limits*/) override;

private:
    Board board_;
};

} // namespace chess
