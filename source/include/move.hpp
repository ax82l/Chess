// move.hpp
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
