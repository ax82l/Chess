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
#include <algorithm>
#include <cstdlib>

namespace chess {

Board::Board() {
    setStartPosition();
}

void Board::setStartPosition() {
    loadFEN("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
}

void Board::clear() {
    squares_.fill(Piece{});
    sideToMove_ = Color::WHITE;
    castleWK_ = castleWQ_ = castleBK_ = castleBQ_ = false;
    enPassantSquare_ = NO_SQUARE;
    halfmoveClock_ = 0;
    fullmoveNumber_ = 1;
    touch();
}

bool Board::parseFEN(const std::string& fen, std::string& error) {
    squares_.fill(Piece{});
    std::istringstream ss(fen);
    std::string boardPart, sideStr, castleStr, epStr;
    int halfmove = 0, fullmove = 1;

    if (!(ss >> boardPart >> sideStr >> castleStr >> epStr)) {
        error = "A FEN needs at least 4 space-separated fields.";
        return false;
    }
    if (!(ss >> halfmove)) halfmove = 0;
    if (!(ss >> fullmove)) fullmove = 1;
    halfmove = std::clamp(halfmove, 0, MAX_HALFMOVE_CLOCK);
    fullmove = std::clamp(fullmove, 1, MAX_FULLMOVE_NUMBER);

    int file = 0, rank = 7;
    for (char c : boardPart) {
        if (c == '/') {
            if (file != 8 || rank == 0) {
                error = "The piece placement needs 8 ranks of 8 files.";
                return false;
            }
            file = 0; rank--; continue;
        }
        if (isdigit(static_cast<unsigned char>(c))) {
            if (c < '1' || c > '8') {
                error = std::string("Invalid digit '") + c + "' in the piece placement.";
                return false;
            }
            file += c - '0';
            continue;
        }
        Color color = isupper(static_cast<unsigned char>(c)) ? Color::WHITE : Color::BLACK;
        PieceType type = charToPieceType(c);
        if (type == PieceType::NONE && tolower(c) == 'p') type = PieceType::PAWN;
        if (type == PieceType::NONE) {
            error = std::string("Unknown piece '") + c + "' in the piece placement.";
            return false;
        }
        if (!onBoard(file, rank)) {
            error = "The piece placement doesn't fit on the board.";
            return false;
        }
        squares_[makeSquare(file, rank)] = Piece{type, color};
        file++;
    }

    if (file != 8 || rank != 0) {
        error = "The piece placement needs 8 ranks of 8 files.";
        return false;
    }

    if (sideStr != "w" && sideStr != "b") {
        error = "The side to move must be 'w' or 'b'.";
        return false;
    }
    sideToMove_ = (sideStr == "b") ? Color::BLACK : Color::WHITE;

    if (castleStr != "-") {
        for (char c : castleStr) {
            if (c != 'K' && c != 'Q' && c != 'k' && c != 'q') {
                error = "The castling field may only contain K, Q, k, q or '-'.";
                return false;
            }
        }
    }
    castleWK_ = castleStr.find('K') != std::string::npos;
    castleWQ_ = castleStr.find('Q') != std::string::npos;
    castleBK_ = castleStr.find('k') != std::string::npos;
    castleBQ_ = castleStr.find('q') != std::string::npos;

    enPassantSquare_ = NO_SQUARE;
    if (epStr != "-") {
        Square ep = squareFromString(epStr);
        if (ep == NO_SQUARE) {
            error = "The en passant field must be '-' or a square such as e3.";
            return false;
        }
        int dir = sideToMove_ == Color::WHITE ? 1 : -1;
        int f = fileOf(ep), r = rankOf(ep);
        if (r == (sideToMove_ == Color::WHITE ? 5 : 2) && squares_[ep].isEmpty()
            && squares_[makeSquare(f, r + dir)].isEmpty()) {
            Piece victim = squares_[makeSquare(f, r - dir)];
            if (victim.type == PieceType::PAWN && victim.color != sideToMove_) enPassantSquare_ = ep;
        }
    }

    halfmoveClock_ = halfmove;
    fullmoveNumber_ = fullmove;
    return true;
}

bool Board::loadFEN(const std::string& fen, std::string* error) {
    Board candidate{EmptyTag{}};
    std::string reason;
    if (!candidate.parseFEN(fen, reason)) {
        if (error) *error = reason;
        return false;
    }
    candidate.touch();
    *this = candidate;
    return true;
}

std::string Board::validationError() const {
    int whiteKings = 0, blackKings = 0;
    for (Square sq = 0; sq < 64; sq++) {
        const Piece& p = squares_[sq];
        if (p.type == PieceType::KING) (p.color == Color::WHITE ? whiteKings : blackKings)++;
        if (p.type == PieceType::PAWN && (rankOf(sq) == 0 || rankOf(sq) == 7)) {
            return "A pawn cannot stand on the first or last rank.";
        }
    }
    if (whiteKings != 1 || blackKings != 1) return "Each side needs exactly one king.";
    Color waiting = (sideToMove_ == Color::WHITE) ? Color::BLACK : Color::WHITE;
    if (isInCheck(waiting)) return "The side that is not to move cannot be in check.";
    return "";
}

bool Board::operator==(const Board& other) const {
    for (Square sq = 0; sq < 64; sq++) {
        if (squares_[sq].type != other.squares_[sq].type || squares_[sq].color != other.squares_[sq].color) return false;
    }
    return sideToMove_ == other.sideToMove_
        && castleWK_ == other.castleWK_ && castleWQ_ == other.castleWQ_
        && castleBK_ == other.castleBK_ && castleBQ_ == other.castleBQ_
        && enPassantSquare_ == other.enPassantSquare_
        && halfmoveClock_ == other.halfmoveClock_
        && fullmoveNumber_ == other.fullmoveNumber_;
}

bool Board::hasLegalEnPassant() const {
    if (enPassantSquare_ == NO_SQUARE) return false;
    int f = fileOf(enPassantSquare_);
    int r = rankOf(enPassantSquare_);
    int pawnRank = (sideToMove_ == Color::WHITE) ? r - 1 : r + 1;
    for (int df : {-1, 1}) {
        int nf = f + df;
        if (!onBoard(nf, pawnRank)) continue;
        Piece p = squares_[makeSquare(nf, pawnRank)];
        if (p.type != PieceType::PAWN || p.color != sideToMove_) continue;
        Move m;
        m.from = makeSquare(nf, pawnRank);
        m.to = enPassantSquare_;
        m.movedPiece = PieceType::PAWN;
        m.capturedPiece = PieceType::PAWN;
        m.isEnPassant = true;
        Board scratch = *this;
        UndoInfo undo;
        scratch.makeMove(m, undo);
        if (!scratch.isInCheck(sideToMove_)) return true;
    }
    return false;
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

    out << (hasLegalEnPassant() ? squareToString(enPassantSquare_) : std::string("-")) << ' ';
    out << halfmoveClock_ << ' ' << fullmoveNumber_;
    return out.str();
}

std::string Board::toEngineFEN() const {
    Board copy = *this;
    auto is = [&](Square sq, PieceType t, Color c) { return squares_[sq].type == t && squares_[sq].color == c; };
    bool wk = is(makeSquare(4, 0), PieceType::KING, Color::WHITE);
    bool bk = is(makeSquare(4, 7), PieceType::KING, Color::BLACK);
    copy.castleWK_ = castleWK_ && wk && is(makeSquare(7, 0), PieceType::ROOK, Color::WHITE);
    copy.castleWQ_ = castleWQ_ && wk && is(makeSquare(0, 0), PieceType::ROOK, Color::WHITE);
    copy.castleBK_ = castleBK_ && bk && is(makeSquare(7, 7), PieceType::ROOK, Color::BLACK);
    copy.castleBQ_ = castleBQ_ && bk && is(makeSquare(0, 7), PieceType::ROOK, Color::BLACK);
    return copy.toFEN();
}

bool Board::isInsufficientMaterial() const {
    int knights = 0, light = 0, dark = 0;
    for (Square sq = 0; sq < 64; sq++) {
        switch (squares_[sq].type) {
            case PieceType::PAWN: case PieceType::ROOK: case PieceType::QUEEN: return false;
            case PieceType::KNIGHT: knights++; break;
            case PieceType::BISHOP: ((fileOf(sq) + rankOf(sq)) % 2 ? light : dark)++; break;
            default: break;
        }
    }
    if (knights + light + dark <= 1) return true;
    return knights == 0 && (light == 0 || dark == 0);
}

bool Board::canPossiblyMate(Color color) const {
    int minors = 0, enemyPieces = 0;
    for (Square sq = 0; sq < 64; sq++) {
        Piece p = squares_[sq];
        if (p.isEmpty() || p.type == PieceType::KING) continue;
        if (p.color != color) { enemyPieces++; continue; }
        if (p.type != PieceType::KNIGHT && p.type != PieceType::BISHOP) return true;
        minors++;
    }
    return minors > 1 || (minors == 1 && enemyPieces > 0);
}

std::string Board::positionKey() const {
    std::string key;
    key.reserve(64 + 8);
    for (Square sq = 0; sq < 64; sq++) {
        Piece p = squares_[sq];
        if (p.isEmpty()) { key += '.'; continue; }
        char c = pieceToChar(p.type);
        key += (char)(p.color == Color::WHITE ? toupper(c) : tolower(c));
    }
    key += (sideToMove_ == Color::WHITE) ? 'w' : 'b';
    key += castleWK_ ? 'K' : '-';
    key += castleWQ_ ? 'Q' : '-';
    key += castleBK_ ? 'k' : '-';
    key += castleBQ_ ? 'q' : '-';
    key += hasLegalEnPassant() ? squareToString(enPassantSquare_) : std::string("--");
    return key;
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

    int pawnRankOffset = (bySide == Color::WHITE) ? -1 : 1;
    for (int df : {-1, 1}) {
        int f = tf + df, r = tr + pawnRankOffset;
        if (onBoard(f, r)) {
            Piece p = squares_[makeSquare(f, r)];
            if (p.type == PieceType::PAWN && p.color == bySide) return true;
        }
    }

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
    if (king == NO_SQUARE) return false;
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

    if (onBoard(f, r + dir) && squares_[makeSquare(f, r + dir)].isEmpty()) {
        addWithPromotion(makeSquare(f, r + dir), PieceType::NONE, false);

        if (r == startRank && squares_[makeSquare(f, r + 2 * dir)].isEmpty()) {
            Move m;
            m.from = from; m.to = makeSquare(f, r + 2 * dir); m.movedPiece = PieceType::PAWN;
            out.push_back(m);
        }
    }

    for (int df : {-1, 1}) {
        int nf = f + df, nr = r + dir;
        if (!onBoard(nf, nr)) continue;
        Square to = makeSquare(nf, nr);
        Piece target = squares_[to];
        if (!target.isEmpty() && target.color != pawn.color) {
            addWithPromotion(to, target.type, false);
        } else if (to == enPassantSquare_ && target.isEmpty()
                   && squares_[makeSquare(nf, r)].type == PieceType::PAWN
                   && squares_[makeSquare(nf, r)].color != pawn.color) {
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
                break;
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

    Color us = king.color;
    int rank = (us == Color::WHITE) ? 0 : 7;
    bool kingSide = (us == Color::WHITE) ? castleWK_ : castleBK_;
    bool queenSide = (us == Color::WHITE) ? castleWQ_ : castleBQ_;

    if (kingSide && canCastle(us, from, true)) {
        Move m; m.from = from; m.to = makeSquare(6, rank); m.movedPiece = PieceType::KING;
        m.isCastleKingside = true;
        out.push_back(m);
    }
    if (queenSide && canCastle(us, from, false)) {
        Move m; m.from = from; m.to = makeSquare(2, rank); m.movedPiece = PieceType::KING;
        m.isCastleQueenside = true;
        out.push_back(m);
    }
}

Square Board::findCastlingRookSquare(Color us, int rank, bool kingSide) const {
    if (kingSide) {
        for (int f = 7; f >= 0; f--) {
            Square sq = makeSquare(f, rank);
            if (squares_[sq].type == PieceType::ROOK && squares_[sq].color == us) return sq;
        }
    } else {
        for (int f = 0; f <= 7; f++) {
            Square sq = makeSquare(f, rank);
            if (squares_[sq].type == PieceType::ROOK && squares_[sq].color == us) return sq;
        }
    }
    return NO_SQUARE;
}

bool Board::canCastle(Color us, Square kingSq, bool kingSide) const {
    int rank = rankOf(kingSq);
    if (rank != (us == Color::WHITE ? 0 : 7)) return false;
    Square rookSq = findCastlingRookSquare(us, rank, kingSide);
    if (rookSq == NO_SQUARE) return false;

    int kingFile = fileOf(kingSq);
    int rookFile = fileOf(rookSq);
    int destKingFile = kingSide ? 6 : 2;
    int destRookFile = kingSide ? 5 : 3;

    int lo = std::min({kingFile, rookFile, destKingFile, destRookFile});
    int hi = std::max({kingFile, rookFile, destKingFile, destRookFile});
    for (int f = lo; f <= hi; f++) {
        Square sq = makeSquare(f, rank);
        if (sq == kingSq || sq == rookSq) continue;
        if (!squares_[sq].isEmpty()) return false;
    }

    Color enemy = opposite(us);
    int step = (destKingFile > kingFile) ? 1 : (destKingFile < kingFile ? -1 : 0);
    for (int f = kingFile; ; f += step) {
        if (isSquareAttacked(makeSquare(f, rank), enemy)) return false;
        if (f == destKingFile) break;
    }
    return true;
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

    Board scratch = *this;
    Color us = sideToMove_;
    for (const Move& m : pseudoMoves) {
        UndoInfo undo;
        scratch.makeMove(m, undo);
        if (!scratch.isInCheck(us)) legalMoves.push_back(m);
        scratch.unmakeMove(undo);
    }
    return legalMoves;
}

bool Board::hasLegalMoves() const {
    std::vector<Move> pseudoMoves;
    generatePseudoLegalMoves(pseudoMoves);

    Board scratch = *this;
    Color us = sideToMove_;
    for (const Move& m : pseudoMoves) {
        UndoInfo undo;
        scratch.makeMove(m, undo);
        bool legal = !scratch.isInCheck(us);
        scratch.unmakeMove(undo);
        if (legal) return true;
    }
    return false;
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

    Square preWQRook = findCastlingRookSquare(Color::WHITE, 0, false);
    Square preWKRook = findCastlingRookSquare(Color::WHITE, 0, true);
    Square preBQRook = findCastlingRookSquare(Color::BLACK, 7, false);
    Square preBKRook = findCastlingRookSquare(Color::BLACK, 7, true);

    enPassantSquare_ = NO_SQUARE;

    if (move.isEnPassant) {
        int dir = (us == Color::WHITE) ? -1 : 1;
        Square capturedSq = makeSquare(fileOf(move.to), rankOf(move.to) + dir);
        squares_[capturedSq] = Piece{};
    }

    if (move.isCastleKingside || move.isCastleQueenside) {
        bool kingSide = move.isCastleKingside;
        Square rookSq = findCastlingRookSquare(us, rankOf(move.from), kingSide);
        Piece rookPiece = (rookSq != NO_SQUARE) ? squares_[rookSq] : Piece{PieceType::ROOK, us};
        Square rookDest = makeSquare(kingSide ? 5 : 3, rankOf(move.from));

        squares_[move.from] = Piece{};
        if (rookSq != NO_SQUARE && rookSq != move.to) squares_[rookSq] = Piece{};
        squares_[move.to] = moving;
        squares_[rookDest] = rookPiece;

        undo.castleRookFrom = rookSq;
        undo.castleRookTo = rookDest;
    } else {
        squares_[move.to] = moving;
        squares_[move.from] = Piece{};

        if (move.promotion != PieceType::NONE) {
            squares_[move.to].type = move.promotion;
        }
    }

    if (moving.type == PieceType::PAWN && abs(rankOf(move.to) - rankOf(move.from)) == 2) {
        int dir = (us == Color::WHITE) ? -1 : 1;
        enPassantSquare_ = makeSquare(fileOf(move.to), rankOf(move.to) + dir);
    }

    if (moving.type == PieceType::KING) {
        if (us == Color::WHITE) { castleWK_ = false; castleWQ_ = false; }
        else { castleBK_ = false; castleBQ_ = false; }
    }
    auto clearRookRight = [&](Square sq) {
        if (sq == preWQRook) castleWQ_ = false;
        if (sq == preWKRook) castleWK_ = false;
        if (sq == preBQRook) castleBQ_ = false;
        if (sq == preBKRook) castleBK_ = false;
    };
    clearRookRight(move.from);
    clearRookRight(move.to);

    if (moving.type == PieceType::PAWN || move.isCapture()) halfmoveClock_ = 0;
    else if (halfmoveClock_ < MAX_HALFMOVE_CLOCK) halfmoveClock_++;

    if (us == Color::BLACK && fullmoveNumber_ < MAX_FULLMOVE_NUMBER) fullmoveNumber_++;
    sideToMove_ = opposite(sideToMove_);
    touch();
}

void Board::unmakeMove(const UndoInfo& undo) {
    const Move& move = undo.move;
    sideToMove_ = opposite(sideToMove_);
    Color us = sideToMove_;

    if (move.isCastleKingside || move.isCastleQueenside) {

        Piece kingPiece = squares_[move.to];
        Piece rookPiece = (undo.castleRookFrom != NO_SQUARE) ? squares_[undo.castleRookTo] : Piece{};

        squares_[move.to] = Piece{};
        if (undo.castleRookFrom != NO_SQUARE && undo.castleRookTo != move.to) {
            squares_[undo.castleRookTo] = Piece{};
        }

        squares_[move.from] = kingPiece;
        if (undo.castleRookFrom != NO_SQUARE) squares_[undo.castleRookFrom] = rookPiece;
    } else {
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
    }

    castleWK_ = undo.prevCastleWK;
    castleWQ_ = undo.prevCastleWQ;
    castleBK_ = undo.prevCastleBK;
    castleBQ_ = undo.prevCastleBQ;
    enPassantSquare_ = undo.prevEnPassant;
    halfmoveClock_ = undo.prevHalfmoveClock;

    if (us == Color::BLACK) fullmoveNumber_--;
    touch();
}

}
