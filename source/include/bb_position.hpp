// bb_position.hpp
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
#include <string>
#include <vector>
#include "bb_types.hpp"
#include "bb_attacks.hpp"

namespace chess::bb {

constexpr int CASTLE_WK = 1, CASTLE_WQ = 2, CASTLE_BK = 4, CASTLE_BQ = 8;

struct StateInfo {
    uint64_t key = 0;
    int castling = 0;
    int ep = NO_SQ;
    int halfmove = 0;
    int captured = NO_PIECE_CODE;
    Mv move;
};

class Position {
public:
    Position();

    void setStart();
    bool setFen(const std::string& fen, std::string* error = nullptr);
    std::string fen() const;

    int side() const { return side_; }
    int pieceOn(int sq) const { return board_[sq]; }
    Bitboard occupied() const { return byColor_[0] | byColor_[1]; }
    Bitboard pieces(int side) const { return byColor_[side]; }
    Bitboard pieces(int side, int kind) const { return byKind_[side][kind]; }
    Bitboard piecesOfKind(int kind) const { return byKind_[0][kind] | byKind_[1][kind]; }
    int kingSquare(int side) const { return lsb(byKind_[side][KING_K]); }
    int epSquare() const { return ep_; }
    int castling() const { return castling_; }
    int halfmoveClock() const { return halfmove_; }
    int fullmoveNumber() const { return fullmove_; }
    uint64_t key() const { return key_; }
    int plyCount() const { return static_cast<int>(history_.size()); }
    Mv lastMove() const { return history_.empty() ? NULL_MV : history_.back().move; }

    Bitboard attackersTo(int sq, Bitboard occ) const;
    Bitboard attackersTo(int sq, int bySide, Bitboard occ) const;
    bool isAttacked(int sq, int bySide) const { return attackersTo(sq, bySide, occupied()) != 0; }
    Bitboard checkers() const { return attackersTo(kingSquare(side_), side_ ^ 1, occupied()); }
    bool inCheck() const { return checkers() != 0; }
    Bitboard pinnedPieces(int side) const;

    void generate(MoveList& out, bool capturesOnly = false) const;
    bool hasLegalMove() const;
    bool isLegal(Mv m) const;
    bool isCheckmate() const;
    bool isStalemate() const;

    void makeMove(Mv m);
    void unmakeMove();
    void makeNullMove();
    void unmakeNullMove();

    bool isRepetition() const;
    bool isInsufficientMaterial() const;
    bool isDrawByRule() const;

    uint64_t computeKey() const;
    uint64_t perft(int depth);

    std::string toUci(Mv m) const;
    Mv parseUci(const std::string& text) const;
    Mv findMove(int from, int to, int promoKind) const;
    bool givesCheck(Mv m);

    int nonPawnMaterial(int side) const;
    int pieceCount() const { return popcount(occupied()); }

private:
    Bitboard byKind_[2][6];
    Bitboard byColor_[2];
    int board_[64];
    int side_ = WHITE_SIDE;
    int castling_ = 0;
    int ep_ = NO_SQ;
    int halfmove_ = 0;
    int fullmove_ = 1;
    uint64_t key_ = 0;
    std::vector<StateInfo> history_;

    void clear();
    void putPiece(int code, int sq);
    void removePiece(int sq);
    void movePiece(int from, int to);
    bool epCapturePossible(int epSq, int side) const;
    void generatePawns(MoveList& out, bool capsOnly, Bitboard target, Bitboard pinned, int ksq) const;
};

}
