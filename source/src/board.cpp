// board.cpp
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
#include "board.hpp"
#include <sstream>
#include <cctype>

namespace chess {

Board::Board() {
    setStartPosition();
}

void Board::setStartPosition() {
    loadFEN("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
}

bool Board::loadFEN(const std::string& fen) {
    squares_.fill(Piece{});
    std::istringstream ss(fen);
    std::string boardPart, sideStr, castleStr, epStr;
    int halfmove = 0, fullmove = 1;

    if (!(ss >> boardPart >> sideStr >> castleStr >> epStr)) return false;
    ss >> halfmove >> fullmove; // optional in some FEN strings

    // --- Piece placement ---
    int file = 0, rank = 7;
    for (char c : boardPart) {
        if (c == '/') { file = 0; rank--; continue; }
        if (isdigit(static_cast<unsigned char>(c))) { file += c - '0'; continue; }
        Color color = isupper(static_cast<unsigned char>(c)) ? Color::WHITE : Color::BLACK;
        PieceType type = charToPieceType(c);
        if (type == PieceType::NONE && tolower(c) == 'p') type = PieceType::PAWN;
        if (!onBoard(file, rank)) return false;
        squares_[makeSquare(file, rank)] = Piece{type, color};
        file++;
    }

    // --- Side to move ---
    sideToMove_ = (sideStr == "b") ? Color::BLACK : Color::WHITE;

    // --- Castling rights ---
    castleWK_ = castleStr.find('K') != std::string::npos;
    castleWQ_ = castleStr.find('Q') != std::string::npos;
    castleBK_ = castleStr.find('k') != std::string::npos;
    castleBQ_ = castleStr.find('q') != std::string::npos;

    // --- En passant target ---
    enPassantSquare_ = (epStr == "-") ? NO_SQUARE : squareFromString(epStr);

    halfmoveClock_ = halfmove;
    fullmoveNumber_ = fullmove;
    return true;
}

std::string Board::toFEN() const {
    std::ostringstream out;
    for (int rank = 7; rank >= 0; rank--) {
        int emptyRun = 0;
        for (int file = 0; file < 8; file++) {
            Piece p = squares_[makeSquare(file, rank)];
            if (p.isEmpty()) { emptyRun++; continue; }
            if (emptyRun > 0) { out << emptyRun; emptyRun = 0; }
            char c = pieceToChar(p.type);
            out << (char)(p.color == Color::WHITE ? toupper(c) : tolower(c));
        }
        if (emptyRun > 0) out << emptyRun;
        if (rank > 0) out << '/';
    }

    out << ' ' << (sideToMove_ == Color::WHITE ? 'w' : 'b') << ' ';

    std::string castle;
    if (castleWK_) castle += 'K';
    if (castleWQ_) castle += 'Q';
    if (castleBK_) castle += 'k';
    if (castleBQ_) castle += 'q';
    out << (castle.empty() ? "-" : castle) << ' ';

    out << (enPassantSquare_ == NO_SQUARE ? "-" : squareToString(enPassantSquare_)) << ' ';
    out << halfmoveClock_ << ' ' << fullmoveNumber_;
    return out.str();
}

Square Board::kingSquare(Color color) const {
    for (Square sq = 0; sq < 64; sq++) {
        const Piece& p = squares_[sq];
        if (p.type == PieceType::KING && p.color == color) return sq;
    }
    return NO_SQUARE;
}

bool Board::isSquareAttacked(Square target, Color bySide) const {
    int tf = fileOf(target), tr = rankOf(target);

    // Pawn attacks: a pawn on (f,r) attacks diagonally forward.
    int pawnRankOffset = (bySide == Color::WHITE) ? -1 : 1; // attacker's pawn sits behind the attack
    for (int df : {-1, 1}) {
        int f = tf + df, r = tr + pawnRankOffset;
        if (onBoard(f, r)) {
            Piece p = squares_[makeSquare(f, r)];
            if (p.type == PieceType::PAWN && p.color == bySide) return true;
        }
    }

    // Knight attacks
    static const std::pair<int,int> knightOffsets[] = {
        {1,2},{2,1},{2,-1},{1,-2},{-1,-2},{-2,-1},{-2,1},{-1,2}
    };
    for (auto [df, dr] : knightOffsets) {
        int f = tf + df, r = tr + dr;
        if (onBoard(f, r)) {
            Piece p = squares_[makeSquare(f, r)];
            if (p.type == PieceType::KNIGHT && p.color == bySide) return true;
        }
    }

    // King attacks (adjacent squares)
    for (int df = -1; df <= 1; df++) {
        for (int dr = -1; dr <= 1; dr++) {
            if (df == 0 && dr == 0) continue;
            int f = tf + df, r = tr + dr;
            if (onBoard(f, r)) {
                Piece p = squares_[makeSquare(f, r)];
                if (p.type == PieceType::KING && p.color == bySide) return true;
            }
        }
    }

    // Sliding pieces: bishop/queen on diagonals, rook/queen on files/ranks.
    static const std::pair<int,int> diagDirs[] = {{1,1},{1,-1},{-1,1},{-1,-1}};
    static const std::pair<int,int> straightDirs[] = {{1,0},{-1,0},{0,1},{0,-1}};

    for (auto [df, dr] : diagDirs) {
        int f = tf + df, r = tr + dr;
        while (onBoard(f, r)) {
            Piece p = squares_[makeSquare(f, r)];
            if (!p.isEmpty()) {
                if (p.color == bySide && (p.type == PieceType::BISHOP || p.type == PieceType::QUEEN))
                    return true;
                break;
            }
            f += df; r += dr;
        }
    }
    for (auto [df, dr] : straightDirs) {
        int f = tf + df, r = tr + dr;
        while (onBoard(f, r)) {
            Piece p = squares_[makeSquare(f, r)];
            if (!p.isEmpty()) {
                if (p.color == bySide && (p.type == PieceType::ROOK || p.type == PieceType::QUEEN))
                    return true;
                break;
            }
            f += df; r += dr;
        }
    }

    return false;
}

bool Board::isInCheck(Color color) const {
    Square king = kingSquare(color);
    if (king == NO_SQUARE) return false; // shouldn't happen in a valid position
    return isSquareAttacked(king, opposite(color));
}

void Board::generatePawnMoves(Square from, std::vector<Move>& out) const {
    Piece pawn = squares_[from];
    int dir = (pawn.color == Color::WHITE) ? 1 : -1;
    int startRank = (pawn.color == Color::WHITE) ? 1 : 6;
    int promoRank = (pawn.color == Color::WHITE) ? 7 : 0;
    int f = fileOf(from), r = rankOf(from);

    auto addWithPromotion = [&](Square to, PieceType captured, bool ep) {
        int toRank = rankOf(to);
        if (toRank == promoRank) {
            for (PieceType promo : {PieceType::QUEEN, PieceType::ROOK, PieceType::BISHOP, PieceType::KNIGHT}) {
                Move m;
                m.from = from; m.to = to; m.movedPiece = PieceType::PAWN;
                m.capturedPiece = captured; m.promotion = promo; m.isEnPassant = ep;
                out.push_back(m);
            }
        } else {
            Move m;
            m.from = from; m.to = to; m.movedPiece = PieceType::PAWN;
            m.capturedPiece = captured; m.isEnPassant = ep;
            out.push_back(m);
        }
    };

    // Single push
    if (onBoard(f, r + dir) && squares_[makeSquare(f, r + dir)].isEmpty()) {
        addWithPromotion(makeSquare(f, r + dir), PieceType::NONE, false);
        // Double push from starting rank
        if (r == startRank && squares_[makeSquare(f, r + 2 * dir)].isEmpty()) {
            Move m;
            m.from = from; m.to = makeSquare(f, r + 2 * dir); m.movedPiece = PieceType::PAWN;
            out.push_back(m);
        }
    }

    // Captures (including en passant)
    for (int df : {-1, 1}) {
        int nf = f + df, nr = r + dir;
        if (!onBoard(nf, nr)) continue;
        Square to = makeSquare(nf, nr);
        Piece target = squares_[to];
        if (!target.isEmpty() && target.color != pawn.color) {
            addWithPromotion(to, target.type, false);
        } else if (to == enPassantSquare_) {
            addWithPromotion(to, PieceType::PAWN, true);
        }
    }
}

void Board::generateKnightMoves(Square from, std::vector<Move>& out) const {
    Piece knight = squares_[from];
    static const std::pair<int,int> offsets[] = {
        {1,2},{2,1},{2,-1},{1,-2},{-1,-2},{-2,-1},{-2,1},{-1,2}
    };
    int f = fileOf(from), r = rankOf(from);
    for (auto [df, dr] : offsets) {
        int nf = f + df, nr = r + dr;
        if (!onBoard(nf, nr)) continue;
        Square to = makeSquare(nf, nr);
        Piece target = squares_[to];
        if (target.isEmpty() || target.color != knight.color) {
            Move m; m.from = from; m.to = to; m.movedPiece = PieceType::KNIGHT;
            m.capturedPiece = target.type;
            out.push_back(m);
        }
    }
}

void Board::generateSlidingMoves(Square from, const std::vector<std::pair<int,int>>& dirs,
                                  std::vector<Move>& out) const {
    Piece piece = squares_[from];
    int f = fileOf(from), r = rankOf(from);
    for (auto [df, dr] : dirs) {
        int nf = f + df, nr = r + dr;
        while (onBoard(nf, nr)) {
            Square to = makeSquare(nf, nr);
            Piece target = squares_[to];
            if (target.isEmpty()) {
                Move m; m.from = from; m.to = to; m.movedPiece = piece.type;
                out.push_back(m);
            } else {
                if (target.color != piece.color) {
                    Move m; m.from = from; m.to = to; m.movedPiece = piece.type;
                    m.capturedPiece = target.type;
                    out.push_back(m);
                }
                break; // blocked, stop sliding this direction
            }
            nf += df; nr += dr;
        }
    }
}

void Board::generateKingMoves(Square from, std::vector<Move>& out) const {
    Piece king = squares_[from];
    int f = fileOf(from), r = rankOf(from);
    for (int df = -1; df <= 1; df++) {
        for (int dr = -1; dr <= 1; dr++) {
            if (df == 0 && dr == 0) continue;
            int nf = f + df, nr = r + dr;
            if (!onBoard(nf, nr)) continue;
            Square to = makeSquare(nf, nr);
            Piece target = squares_[to];
            if (target.isEmpty() || target.color != king.color) {
                Move m; m.from = from; m.to = to; m.movedPiece = PieceType::KING;
                m.capturedPiece = target.type;
                out.push_back(m);
            }
        }
    }

    // Castling: squares between king and rook must be empty, and the king
    // may not currently be in check, pass through, or land on an attacked square.
    Color us = king.color;
    Color enemy = opposite(us);
    int rank = (us == Color::WHITE) ? 0 : 7;
    bool kingSide = (us == Color::WHITE) ? castleWK_ : castleBK_;
    bool queenSide = (us == Color::WHITE) ? castleWQ_ : castleBQ_;

    if (kingSide &&
        squares_[makeSquare(5, rank)].isEmpty() && squares_[makeSquare(6, rank)].isEmpty() &&
        !isSquareAttacked(makeSquare(4, rank), enemy) &&
        !isSquareAttacked(makeSquare(5, rank), enemy) &&
        !isSquareAttacked(makeSquare(6, rank), enemy)) {
        Move m; m.from = from; m.to = makeSquare(6, rank); m.movedPiece = PieceType::KING;
        m.isCastleKingside = true;
        out.push_back(m);
    }
    if (queenSide &&
        squares_[makeSquare(3, rank)].isEmpty() && squares_[makeSquare(2, rank)].isEmpty() &&
        squares_[makeSquare(1, rank)].isEmpty() &&
        !isSquareAttacked(makeSquare(4, rank), enemy) &&
        !isSquareAttacked(makeSquare(3, rank), enemy) &&
        !isSquareAttacked(makeSquare(2, rank), enemy)) {
        Move m; m.from = from; m.to = makeSquare(2, rank); m.movedPiece = PieceType::KING;
        m.isCastleQueenside = true;
        out.push_back(m);
    }
}

void Board::generatePseudoLegalMoves(std::vector<Move>& out) const {
    static const std::vector<std::pair<int,int>> diagDirs = {{1,1},{1,-1},{-1,1},{-1,-1}};
    static const std::vector<std::pair<int,int>> straightDirs = {{1,0},{-1,0},{0,1},{0,-1}};
    static const std::vector<std::pair<int,int>> allDirs = {{1,1},{1,-1},{-1,1},{-1,-1},{1,0},{-1,0},{0,1},{0,-1}};

    for (Square sq = 0; sq < 64; sq++) {
        Piece p = squares_[sq];
        if (p.isEmpty() || p.color != sideToMove_) continue;
        switch (p.type) {
            case PieceType::PAWN:   generatePawnMoves(sq, out); break;
            case PieceType::KNIGHT: generateKnightMoves(sq, out); break;
            case PieceType::BISHOP: generateSlidingMoves(sq, diagDirs, out); break;
            case PieceType::ROOK:   generateSlidingMoves(sq, straightDirs, out); break;
            case PieceType::QUEEN:  generateSlidingMoves(sq, allDirs, out); break;
            case PieceType::KING:   generateKingMoves(sq, out); break;
            default: break;
        }
    }
}

std::vector<Move> Board::generateLegalMoves() const {
    std::vector<Move> pseudoMoves;
    generatePseudoLegalMoves(pseudoMoves);

    std::vector<Move> legalMoves;
    legalMoves.reserve(pseudoMoves.size());

    for (const Move& m : pseudoMoves) {
        // Try the move on a scratch copy of the board; keep it only if our
        // own king is safe afterwards. Simple and correct, if not the fastest.
        Board scratch = *this;
        UndoInfo undo;
        scratch.makeMove(m, undo);
        if (!scratch.isInCheck(sideToMove_)) {
            legalMoves.push_back(m);
        }
    }
    return legalMoves;
}

void Board::makeMove(const Move& move, UndoInfo& undo) {
    undo.move = move;
    undo.prevCastleWK = castleWK_;
    undo.prevCastleWQ = castleWQ_;
    undo.prevCastleBK = castleBK_;
    undo.prevCastleBQ = castleBQ_;
    undo.prevEnPassant = enPassantSquare_;
    undo.prevHalfmoveClock = halfmoveClock_;

    Piece moving = squares_[move.from];
    Color us = moving.color;

    // Reset en passant target; it will be re-set below only for double pawn pushes.
    enPassantSquare_ = NO_SQUARE;

    // Handle en passant capture: the captured pawn is NOT on the destination square.
    if (move.isEnPassant) {
        int dir = (us == Color::WHITE) ? -1 : 1;
        Square capturedSq = makeSquare(fileOf(move.to), rankOf(move.to) + dir);
        squares_[capturedSq] = Piece{};
    }

    // Move the piece.
    squares_[move.to] = moving;
    squares_[move.from] = Piece{};

    // Handle promotion.
    if (move.promotion != PieceType::NONE) {
        squares_[move.to].type = move.promotion;
    }

    // Handle castling: also move the rook.
    if (move.isCastleKingside) {
        int rank = rankOf(move.from);
        squares_[makeSquare(5, rank)] = squares_[makeSquare(7, rank)];
        squares_[makeSquare(7, rank)] = Piece{};
    } else if (move.isCastleQueenside) {
        int rank = rankOf(move.from);
        squares_[makeSquare(3, rank)] = squares_[makeSquare(0, rank)];
        squares_[makeSquare(0, rank)] = Piece{};
    }

    // Double pawn push sets the new en passant target square.
    if (moving.type == PieceType::PAWN && abs(rankOf(move.to) - rankOf(move.from)) == 2) {
        int dir = (us == Color::WHITE) ? -1 : 1;
        enPassantSquare_ = makeSquare(fileOf(move.to), rankOf(move.to) + dir);
    }

    // Update castling rights if king or rook moved, or a rook was captured.
    if (moving.type == PieceType::KING) {
        if (us == Color::WHITE) { castleWK_ = false; castleWQ_ = false; }
        else { castleBK_ = false; castleBQ_ = false; }
    }
    auto clearRookRight = [&](Square sq) {
        if (sq == makeSquare(0,0)) castleWQ_ = false;
        if (sq == makeSquare(7,0)) castleWK_ = false;
        if (sq == makeSquare(0,7)) castleBQ_ = false;
        if (sq == makeSquare(7,7)) castleBK_ = false;
    };
    clearRookRight(move.from);
    clearRookRight(move.to);

    // Halfmove clock: resets on pawn move or capture, otherwise increments.
    if (moving.type == PieceType::PAWN || move.isCapture()) halfmoveClock_ = 0;
    else halfmoveClock_++;

    if (us == Color::BLACK) fullmoveNumber_++;
    sideToMove_ = opposite(sideToMove_);
}

void Board::unmakeMove(const UndoInfo& undo) {
    const Move& move = undo.move;
    sideToMove_ = opposite(sideToMove_);
    Color us = sideToMove_;

    Piece moved = squares_[move.to];
    if (move.promotion != PieceType::NONE) moved.type = PieceType::PAWN;

    squares_[move.from] = moved;
    squares_[move.to] = Piece{};

    if (move.isEnPassant) {
        int dir = (us == Color::WHITE) ? -1 : 1;
        Square capturedSq = makeSquare(fileOf(move.to), rankOf(move.to) + dir);
        squares_[capturedSq] = Piece{PieceType::PAWN, opposite(us)};
    } else if (move.capturedPiece != PieceType::NONE) {
        squares_[move.to] = Piece{move.capturedPiece, opposite(us)};
    }

    if (move.isCastleKingside) {
        int rank = rankOf(move.from);
        squares_[makeSquare(7, rank)] = squares_[makeSquare(5, rank)];
        squares_[makeSquare(5, rank)] = Piece{};
    } else if (move.isCastleQueenside) {
        int rank = rankOf(move.from);
        squares_[makeSquare(0, rank)] = squares_[makeSquare(3, rank)];
        squares_[makeSquare(3, rank)] = Piece{};
    }

    castleWK_ = undo.prevCastleWK;
    castleWQ_ = undo.prevCastleWQ;
    castleBK_ = undo.prevCastleBK;
    castleBQ_ = undo.prevCastleBQ;
    enPassantSquare_ = undo.prevEnPassant;
    halfmoveClock_ = undo.prevHalfmoveClock;

    if (us == Color::BLACK) fullmoveNumber_--;
}

} // namespace chess
