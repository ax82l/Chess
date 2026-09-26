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
// Mailbox-style (simple 8x8 array) chess board. Not the fastest possible
// representation, but easy to read and correct — a good foundation for a
// starter project. Optimize to bitboards later if you need raw speed.
#pragma once
#include <array>
#include <string>
#include <vector>
#include "chess_types.hpp"
#include "move.hpp"

namespace chess {

// Snapshot of the state needed to undo a move without recomputing it.
struct UndoInfo {
    Move move;
    bool prevCastleWK, prevCastleWQ, prevCastleBK, prevCastleBQ;
    Square prevEnPassant;
    int prevHalfmoveClock;
};

class Board {
public:
    Board();

    // Sets up the standard starting position.
    void setStartPosition();

    // Loads a position from a FEN string. Returns false if the FEN is malformed.
    bool loadFEN(const std::string& fen);

    // Exports the current position as a FEN string.
    std::string toFEN() const;

    // Piece at a square (NONE type if empty).
    Piece pieceAt(Square sq) const { return squares_[sq]; }

    // Directly places (or clears, with Piece{}) a piece on a square,
    // bypassing move legality entirely. For the position editor only —
    // never used during normal play.
    void setPiece(Square sq, Piece p) { squares_[sq] = p; }

    // Raw castling-rights flags, for the editor. These are plain FEN-style
    // permissions ("this side hasn't moved that rook/king yet"), not a
    // check that a rook is literally sitting in a corner — matches how a
    // FEN's KQkq field works, and stays correct even for a hand-edited or
    // Chess960-style setup. Actual castling *move generation* still
    // assumes the standard corner squares (full Chess960 castling is
    // future work, tracked as a known limitation).
    bool castleRightWK() const { return castleWK_; }
    bool castleRightWQ() const { return castleWQ_; }
    bool castleRightBK() const { return castleBK_; }
    bool castleRightBQ() const { return castleBQ_; }
    void setCastleRightWK(bool v) { castleWK_ = v; }
    void setCastleRightWQ(bool v) { castleWQ_ = v; }
    void setCastleRightBK(bool v) { castleBK_ = v; }
    void setCastleRightBQ(bool v) { castleBQ_ = v; }

    Color sideToMove() const { return sideToMove_; }

    // Generates every fully legal move for the side to move
    // (pseudo-legal moves filtered by "does this leave my own king in check").
    std::vector<Move> generateLegalMoves() const;

    // Applies a move to the board (mutates state) and records undo info.
    void makeMove(const Move& move, UndoInfo& undo);

    // Reverts the last move using the undo info from makeMove().
    void unmakeMove(const UndoInfo& undo);

    // True if the given color's king currently sits on an attacked square.
    bool isInCheck(Color color) const;

    // True if `side` currently attacks `square` (used for check + castling legality).
    bool isSquareAttacked(Square square, Color bySide) const;

    Square kingSquare(Color color) const;

    int fullmoveNumber() const { return fullmoveNumber_; }
    int halfmoveClock() const { return halfmoveClock_; }

private:
    std::array<Piece, 64> squares_{};
    Color sideToMove_ = Color::WHITE;

    bool castleWK_ = true, castleWQ_ = true, castleBK_ = true, castleBQ_ = true;
    Square enPassantSquare_ = NO_SQUARE;
    int halfmoveClock_ = 0;
    int fullmoveNumber_ = 1;

    // Pseudo-legal move generation: obeys piece movement rules but does not
    // check whether the move leaves the mover's own king in check.
    void generatePseudoLegalMoves(std::vector<Move>& out) const;
    void generatePawnMoves(Square from, std::vector<Move>& out) const;
    void generateKnightMoves(Square from, std::vector<Move>& out) const;
    void generateSlidingMoves(Square from, const std::vector<std::pair<int,int>>& dirs,
                               std::vector<Move>& out) const;
    void generateKingMoves(Square from, std::vector<Move>& out) const;
};

} // namespace chess
