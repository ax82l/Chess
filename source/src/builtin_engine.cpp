// builtin_engine.cpp
// Chess by ax82l
#include "builtin_engine.hpp"
#include "notation.hpp"
#include <random>

namespace chess {

EngineResult BuiltinEngine::search(const SearchLimits& /*limits*/) {
    std::vector<Move> legal = board_.generateLegalMoves();
    EngineResult result;
    if (legal.empty()) return result; // no legal moves: checkmate or stalemate

    static std::mt19937 rng(std::random_device{}());
    std::uniform_int_distribution<size_t> dist(0, legal.size() - 1);
    Move chosen = legal[dist(rng)];

    result.bestMoveUci = squareToString(chosen.from) + squareToString(chosen.to);
    if (chosen.promotion != PieceType::NONE) {
        result.bestMoveUci += static_cast<char>(tolower(pieceToChar(chosen.promotion)));
    }
    result.depthReached = 1;
    return result;
}

} // namespace chess
