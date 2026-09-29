// board.hpp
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
#include <array>
#include <string>
#include <vector>
#include "chess_types.hpp"
#include "move.hpp"

namespace chess {

struct UndoInfo {
    Move move;
    bool prevCastleWK, prevCastleWQ, prevCastleBK, prevCastleBQ;
    Square prevEnPassant;
    int prevHalfmoveClock;
    Square castleRookFrom = NO_SQUARE;
    Square castleRookTo = NO_SQUARE;
};

class Board {
public:
    Board();

    void setStartPosition();

    bool loadFEN(const std::string& fen);

    std::string toFEN() const;

    Piece pieceAt(Square sq) const { return squares_[sq]; }

    void setPiece(Square sq, Piece p) { squares_[sq] = p; }

    bool castleRightWK() const { return castleWK_; }
    bool castleRightWQ() const { return castleWQ_; }
    bool castleRightBK() const { return castleBK_; }
    bool castleRightBQ() const { return castleBQ_; }
    void setCastleRightWK(bool v) { castleWK_ = v; }
    void setCastleRightWQ(bool v) { castleWQ_ = v; }
    void setCastleRightBK(bool v) { castleBK_ = v; }
    void setCastleRightBQ(bool v) { castleBQ_ = v; }

    Color sideToMove() const { return sideToMove_; }

    std::vector<Move> generateLegalMoves() const;

    void makeMove(const Move& move, UndoInfo& undo);

    void unmakeMove(const UndoInfo& undo);

    bool isInCheck(Color color) const;

    bool isSquareAttacked(Square square, Color bySide) const;

    Square kingSquare(Color color) const;

    int fullmoveNumber() const { return fullmoveNumber_; }
    int halfmoveClock() const { return halfmoveClock_; }

    // Key used for threefold-repetition detection: pieces + side to move +
    // castling rights + en-passant square. Deliberately excludes the
    // halfmove/fullmove counters, which are irrelevant to repetition.
    std::string positionKey() const;

private:
    std::array<Piece, 64> squares_{};
    Color sideToMove_ = Color::WHITE;

    bool castleWK_ = true, castleWQ_ = true, castleBK_ = true, castleBQ_ = true;
    Square enPassantSquare_ = NO_SQUARE;
    int halfmoveClock_ = 0;
    int fullmoveNumber_ = 1;

    void generatePseudoLegalMoves(std::vector<Move>& out) const;
    void generatePawnMoves(Square from, std::vector<Move>& out) const;
    void generateKnightMoves(Square from, std::vector<Move>& out) const;
    void generateSlidingMoves(Square from, const std::vector<std::pair<int,int>>& dirs,
                               std::vector<Move>& out) const;
    void generateKingMoves(Square from, std::vector<Move>& out) const;

    Square findCastlingRookSquare(Color us, int rank, bool kingSide) const;

    bool canCastle(Color us, Square kingSq, bool kingSide) const;
};

}
