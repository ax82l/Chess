// move.hpp
// Chess by ax82l
// A single chess move plus the metadata needed to undo it and to print it
// in SAN (Standard Algebraic Notation) later on.
#pragma once
#include "chess_types.hpp"

namespace chess {

struct Move {
    Square from = NO_SQUARE;
    Square to = NO_SQUARE;

    PieceType movedPiece = PieceType::NONE;
    PieceType capturedPiece = PieceType::NONE; // NONE if no capture
    PieceType promotion = PieceType::NONE;     // NONE unless pawn promotes

    bool isEnPassant = false;
    bool isCastleKingside = false;
    bool isCastleQueenside = false;

    // Filled in after generation, used only for disambiguation / check marks
    // when printing SAN. Not required for move generation itself.
    bool givesCheck = false;
    bool givesCheckmate = false;

    bool isCapture() const { return capturedPiece != PieceType::NONE || isEnPassant; }

    bool operator==(const Move& other) const {
        return from == other.from && to == other.to && promotion == other.promotion;
    }
};

} // namespace chess
