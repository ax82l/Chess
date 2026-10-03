// bb_position.cpp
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
#include "bb_position.hpp"
#include <algorithm>
#include <sstream>

namespace chess::bb {

namespace {

struct Zobrist {
    uint64_t piece[12][64];
    uint64_t castle[16];
    uint64_t epFile[8];
    uint64_t sideKey;
    int castleMask[64];

    Zobrist() {
        uint64_t s = 0x9E3779B97F4A7C15ULL;
        auto next = [&s]() {
            s ^= s >> 12;
            s ^= s << 25;
            s ^= s >> 27;
            return s * 2685821657736338717ULL;
        };
        for (auto& row : piece) for (auto& v : row) v = next();
        for (auto& v : castle) v = next();
        for (auto& v : epFile) v = next();
        sideKey = next();
        for (int& m : castleMask) m = 15;
        castleMask[0] = 15 & ~CASTLE_WQ;
        castleMask[7] = 15 & ~CASTLE_WK;
        castleMask[4] = 15 & ~(CASTLE_WK | CASTLE_WQ);
        castleMask[56] = 15 & ~CASTLE_BQ;
        castleMask[63] = 15 & ~CASTLE_BK;
        castleMask[60] = 15 & ~(CASTLE_BK | CASTLE_BQ);
    }
};

const Zobrist ZOBRIST;

inline const Zobrist& zob() { return ZOBRIST; }

char codeToChar(int code) {
    static const char* map = "PNBRQKpnbrqk";
    return map[code];
}

}

Position::Position() {
    attacks::init();
    clear();
}

void Position::clear() {
    for (int s = 0; s < 2; s++) {
        byColor_[s] = 0;
        for (int k = 0; k < 6; k++) byKind_[s][k] = 0;
    }
    for (int i = 0; i < 64; i++) board_[i] = NO_PIECE_CODE;
    side_ = WHITE_SIDE;
    castling_ = 0;
    ep_ = NO_SQ;
    halfmove_ = 0;
    fullmove_ = 1;
    key_ = 0;
    history_.clear();
    history_.reserve(512);
}

void Position::putPiece(int code, int sq) {
    int s = sideOfCode(code), k = kindOfCode(code);
    byKind_[s][k] |= bit(sq);
    byColor_[s] |= bit(sq);
    board_[sq] = code;
    key_ ^= zob().piece[code][sq];
}

void Position::removePiece(int sq) {
    int code = board_[sq];
    int s = sideOfCode(code), k = kindOfCode(code);
    byKind_[s][k] &= ~bit(sq);
    byColor_[s] &= ~bit(sq);
    board_[sq] = NO_PIECE_CODE;
    key_ ^= zob().piece[code][sq];
}

void Position::movePiece(int from, int to) {
    int code = board_[from];
    int s = sideOfCode(code), k = kindOfCode(code);
    Bitboard fromTo = bit(from) | bit(to);
    byKind_[s][k] ^= fromTo;
    byColor_[s] ^= fromTo;
    board_[from] = NO_PIECE_CODE;
    board_[to] = code;
    key_ ^= zob().piece[code][from] ^ zob().piece[code][to];
}

uint64_t Position::computeKey() const {
    uint64_t k = 0;
    for (int sq = 0; sq < 64; sq++) if (board_[sq] != NO_PIECE_CODE) k ^= zob().piece[board_[sq]][sq];
    if (side_ == BLACK_SIDE) k ^= zob().sideKey;
    k ^= zob().castle[castling_];
    if (ep_ != NO_SQ) k ^= zob().epFile[fileIdx(ep_)];
    return k;
}

bool Position::epCapturePossible(int epSq, int side) const {
    return (attacks::pawn(side ^ 1, epSq) & byKind_[side][PAWN_K]) != 0;
}

void Position::setStart() {
    setFen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
}

bool Position::setFen(const std::string& fenText, std::string* error) {
    auto fail = [&](const char* msg) {
        if (error) *error = msg;
        return false;
    };
    std::istringstream in(fenText);
    std::string placement, sideText, castleText, epText;
    int half = 0, full = 1;
    if (!(in >> placement >> sideText)) return fail("incomplete FEN");
    if (!(in >> castleText)) castleText = "-";
    if (!(in >> epText)) epText = "-";
    if (!(in >> half)) half = 0;
    if (!(in >> full)) full = 1;

    clear();
    int rank = 7, file = 0;
    for (char c : placement) {
        if (c == '/') {
            if (file != 8) return fail("bad rank width");
            rank--;
            file = 0;
            if (rank < 0) return fail("too many ranks");
        } else if (c >= '1' && c <= '8') {
            file += c - '0';
            if (file > 8) return fail("bad rank width");
        } else {
            const char* map = "PNBRQKpnbrqk";
            const char* p = std::char_traits<char>::find(map, 12, c);
            if (!p || file > 7 || rank < 0) return fail("bad piece");
            putPiece(static_cast<int>(p - map), makeSq(file, rank));
            file++;
        }
    }
    if (rank != 0 || file != 8) return fail("bad placement");
    if (popcount(byKind_[0][KING_K]) != 1 || popcount(byKind_[1][KING_K]) != 1) return fail("each side needs one king");
    if ((byKind_[0][PAWN_K] | byKind_[1][PAWN_K]) & (RANK_1_BB | RANK_8_BB)) return fail("pawn on back rank");

    if (sideText == "w") side_ = WHITE_SIDE;
    else if (sideText == "b") side_ = BLACK_SIDE;
    else return fail("bad side");

    castling_ = 0;
    if (castleText != "-") {
        for (char c : castleText) {
            if (c == 'K') castling_ |= CASTLE_WK;
            else if (c == 'Q') castling_ |= CASTLE_WQ;
            else if (c == 'k') castling_ |= CASTLE_BK;
            else if (c == 'q') castling_ |= CASTLE_BQ;
            else return fail("unsupported castling field");
        }
    }
    if (!(board_[4] == pieceCode(WHITE_SIDE, KING_K))) castling_ &= ~(CASTLE_WK | CASTLE_WQ);
    if (!(board_[7] == pieceCode(WHITE_SIDE, ROOK_K))) castling_ &= ~CASTLE_WK;
    if (!(board_[0] == pieceCode(WHITE_SIDE, ROOK_K))) castling_ &= ~CASTLE_WQ;
    if (!(board_[60] == pieceCode(BLACK_SIDE, KING_K))) castling_ &= ~(CASTLE_BK | CASTLE_BQ);
    if (!(board_[63] == pieceCode(BLACK_SIDE, ROOK_K))) castling_ &= ~CASTLE_BK;
    if (!(board_[56] == pieceCode(BLACK_SIDE, ROOK_K))) castling_ &= ~CASTLE_BQ;

    ep_ = NO_SQ;
    if (epText != "-") {
        Square e = squareFromString(epText);
        if (e == NO_SQUARE) return fail("bad en passant square");
        int expectedRank = side_ == WHITE_SIDE ? 5 : 2;
        if (rankIdx(e) == expectedRank && epCapturePossible(e, side_)) ep_ = e;
    }
    halfmove_ = std::max(0, half);
    fullmove_ = std::max(1, full);

    int them = side_ ^ 1;
    if (attackersTo(kingSquare(them), side_, occupied())) return fail("side not to move is in check");
    key_ = computeKey();
    return true;
}

std::string Position::fen() const {
    std::ostringstream out;
    for (int rank = 7; rank >= 0; rank--) {
        int empty = 0;
        for (int file = 0; file < 8; file++) {
            int code = board_[makeSq(file, rank)];
            if (code == NO_PIECE_CODE) { empty++; continue; }
            if (empty) { out << empty; empty = 0; }
            out << codeToChar(code);
        }
        if (empty) out << empty;
        if (rank) out << '/';
    }
    out << (side_ == WHITE_SIDE ? " w " : " b ");
    if (castling_ == 0) out << '-';
    else {
        if (castling_ & CASTLE_WK) out << 'K';
        if (castling_ & CASTLE_WQ) out << 'Q';
        if (castling_ & CASTLE_BK) out << 'k';
        if (castling_ & CASTLE_BQ) out << 'q';
    }
    out << ' ' << (ep_ == NO_SQ ? std::string("-") : squareName(ep_)) << ' ' << halfmove_ << ' ' << fullmove_;
    return out.str();
}

Bitboard Position::attackersTo(int sq, Bitboard occ) const {
    return (attacks::pawn(BLACK_SIDE, sq) & byKind_[WHITE_SIDE][PAWN_K])
         | (attacks::pawn(WHITE_SIDE, sq) & byKind_[BLACK_SIDE][PAWN_K])
         | (attacks::knight(sq) & piecesOfKind(KNIGHT_K))
         | (attacks::king(sq) & piecesOfKind(KING_K))
         | (attacks::rook(sq, occ) & (piecesOfKind(ROOK_K) | piecesOfKind(QUEEN_K)))
         | (attacks::bishop(sq, occ) & (piecesOfKind(BISHOP_K) | piecesOfKind(QUEEN_K)));
}

Bitboard Position::attackersTo(int sq, int bySide, Bitboard occ) const {
    return (attacks::pawn(bySide ^ 1, sq) & byKind_[bySide][PAWN_K])
         | (attacks::knight(sq) & byKind_[bySide][KNIGHT_K])
         | (attacks::king(sq) & byKind_[bySide][KING_K])
         | (attacks::rook(sq, occ) & (byKind_[bySide][ROOK_K] | byKind_[bySide][QUEEN_K]))
         | (attacks::bishop(sq, occ) & (byKind_[bySide][BISHOP_K] | byKind_[bySide][QUEEN_K]));
}

Bitboard Position::pinnedPieces(int side) const {
    int ksq = kingSquare(side);
    int them = side ^ 1;
    Bitboard occ = occupied();
    Bitboard snipers = ((attacks::rook(ksq, 0) & (byKind_[them][ROOK_K] | byKind_[them][QUEEN_K]))
                      | (attacks::bishop(ksq, 0) & (byKind_[them][BISHOP_K] | byKind_[them][QUEEN_K])));
    Bitboard pinned = 0;
    while (snipers) {
        int s = popLsb(snipers);
        Bitboard blockers = attacks::between(ksq, s) & occ;
        if (blockers && !moreThanOne(blockers) && (blockers & byColor_[side])) pinned |= blockers;
    }
    return pinned;
}

void Position::generatePawns(MoveList& out, bool capsOnly, Bitboard target, Bitboard pinned, int ksq) const {
    const int us = side_, them = us ^ 1;
    const Bitboard occ = occupied();
    const Bitboard theirs = byColor_[them];
    const Bitboard pawns = byKind_[us][PAWN_K];
    const int up = us == WHITE_SIDE ? 8 : -8;
    const Bitboard promoRank = us == WHITE_SIDE ? RANK_8_BB : RANK_1_BB;
    const Bitboard thirdRank = us == WHITE_SIDE ? RANK_3_BB : RANK_6_BB;

    auto addPromos = [&](int from, int to, bool capture) {
        if (capsOnly && !capture) {
            out.add(Mv(from, to, Mv::PROMO_Q));
            return;
        }
        int base = capture ? Mv::PROMO_CAP_N : Mv::PROMO_N;
        out.add(Mv(from, to, base + 3));
        out.add(Mv(from, to, base + 2));
        out.add(Mv(from, to, base + 1));
        out.add(Mv(from, to, base));
    };

    Bitboard single = (us == WHITE_SIDE ? shiftNorth(pawns) : shiftSouth(pawns)) & ~occ;
    Bitboard dbl = (us == WHITE_SIDE ? shiftNorth(single & thirdRank) : shiftSouth(single & thirdRank)) & ~occ;
    Bitboard s1 = single & target;
    while (s1) {
        int to = popLsb(s1);
        int from = to - up;
        if ((pinned & bit(from)) && !(attacks::line(ksq, from) & bit(to))) continue;
        if (bit(to) & promoRank) addPromos(from, to, false);
        else if (!capsOnly) out.add(Mv(from, to, Mv::QUIET));
    }
    if (!capsOnly) {
        Bitboard s2 = dbl & target;
        while (s2) {
            int to = popLsb(s2);
            int from = to - 2 * up;
            if ((pinned & bit(from)) && !(attacks::line(ksq, from) & bit(to))) continue;
            out.add(Mv(from, to, Mv::DOUBLE_PUSH));
        }
    }
    Bitboard pb = pawns;
    while (pb) {
        int from = popLsb(pb);
        Bitboard att = attacks::pawn(us, from) & theirs & target;
        if (pinned & bit(from)) att &= attacks::line(ksq, from);
        while (att) {
            int to = popLsb(att);
            if (bit(to) & promoRank) addPromos(from, to, true);
            else out.add(Mv(from, to, Mv::CAPTURE));
        }
    }
    if (ep_ != NO_SQ) {
        int capSq = ep_ - up;
        Bitboard cands = attacks::pawn(them, ep_) & pawns;
        while (cands) {
            int from = popLsb(cands);
            Bitboard occ2 = (occ ^ bit(from) ^ bit(capSq)) | bit(ep_);
            Bitboard theirPawnsAfter = byKind_[them][PAWN_K] ^ bit(capSq);
            bool ok = !(attacks::rook(ksq, occ2) & (byKind_[them][ROOK_K] | byKind_[them][QUEEN_K]))
                   && !(attacks::bishop(ksq, occ2) & (byKind_[them][BISHOP_K] | byKind_[them][QUEEN_K]))
                   && !(attacks::knight(ksq) & byKind_[them][KNIGHT_K])
                   && !(attacks::pawn(us, ksq) & theirPawnsAfter);
            if (ok) out.add(Mv(from, ep_, Mv::EP));
        }
    }
}

void Position::generate(MoveList& out, bool capsOnly) const {
    const int us = side_, them = us ^ 1;
    const Bitboard occ = occupied();
    const Bitboard ours = byColor_[us], theirs = byColor_[them];
    const int ksq = kingSquare(us);
    const Bitboard chk = attackersTo(ksq, them, occ);
    const Bitboard pinned = pinnedPieces(us);

    Bitboard km = attacks::king(ksq) & ~ours;
    if (capsOnly && !chk) km &= theirs;
    const Bitboard occNoKing = occ ^ bit(ksq);
    while (km) {
        int to = popLsb(km);
        if (attackersTo(to, them, occNoKing)) continue;
        out.add(Mv(ksq, to, (theirs & bit(to)) ? Mv::CAPTURE : Mv::QUIET));
    }
    if (moreThanOne(chk)) return;

    Bitboard target = ~ours;
    if (chk) target = attacks::between(ksq, lsb(chk)) | chk;
    else if (capsOnly) target = theirs;

    for (int kind = KNIGHT_K; kind <= QUEEN_K; kind++) {
        Bitboard bb = byKind_[us][kind];
        while (bb) {
            int from = popLsb(bb);
            Bitboard att = attacks::ofKind(kind, from, occ) & target;
            if (pinned & bit(from)) att &= attacks::line(ksq, from);
            while (att) {
                int to = popLsb(att);
                out.add(Mv(from, to, (theirs & bit(to)) ? Mv::CAPTURE : Mv::QUIET));
            }
        }
    }
    generatePawns(out, capsOnly, target, pinned, ksq);

    if (!capsOnly && !chk) {
        if (us == WHITE_SIDE) {
            if ((castling_ & CASTLE_WK) && !(occ & (bit(5) | bit(6))) && !attackersTo(5, them, occ) && !attackersTo(6, them, occ))
                out.add(Mv(4, 6, Mv::KING_CASTLE));
            if ((castling_ & CASTLE_WQ) && !(occ & (bit(1) | bit(2) | bit(3))) && !attackersTo(3, them, occ) && !attackersTo(2, them, occ))
                out.add(Mv(4, 2, Mv::QUEEN_CASTLE));
        } else {
            if ((castling_ & CASTLE_BK) && !(occ & (bit(61) | bit(62))) && !attackersTo(61, them, occ) && !attackersTo(62, them, occ))
                out.add(Mv(60, 62, Mv::KING_CASTLE));
            if ((castling_ & CASTLE_BQ) && !(occ & (bit(57) | bit(58) | bit(59))) && !attackersTo(59, them, occ) && !attackersTo(58, them, occ))
                out.add(Mv(60, 58, Mv::QUEEN_CASTLE));
        }
    }
}

bool Position::hasLegalMove() const {
    MoveList ml;
    generate(ml, false);
    return ml.size() > 0;
}

bool Position::isLegal(Mv m) const {
    MoveList ml;
    generate(ml, false);
    for (Mv x : ml) if (x == m) return true;
    return false;
}

bool Position::isCheckmate() const { return inCheck() && !hasLegalMove(); }
bool Position::isStalemate() const { return !inCheck() && !hasLegalMove(); }

void Position::makeMove(Mv m) {
    const int us = side_, them = us ^ 1;
    const int from = m.from(), to = m.to(), flag = m.flag();
    const int up = us == WHITE_SIDE ? 8 : -8;
    const int piece = board_[from];

    StateInfo st;
    st.key = key_;
    st.castling = castling_;
    st.ep = ep_;
    st.halfmove = halfmove_;
    st.move = m;
    st.captured = (flag == Mv::EP) ? pieceCode(them, PAWN_K) : board_[to];

    key_ ^= zob().sideKey;
    if (ep_ != NO_SQ) key_ ^= zob().epFile[fileIdx(ep_)];
    key_ ^= zob().castle[castling_];

    halfmove_++;
    if (kindOfCode(piece) == PAWN_K || st.captured != NO_PIECE_CODE) halfmove_ = 0;
    ep_ = NO_SQ;

    if (flag == Mv::EP) removePiece(to - up);
    else if (st.captured != NO_PIECE_CODE) removePiece(to);

    movePiece(from, to);

    if (m.isPromotion()) {
        removePiece(to);
        putPiece(pieceCode(us, m.promoKind()), to);
    } else if (flag == Mv::KING_CASTLE) {
        movePiece(to + 1, to - 1);
    } else if (flag == Mv::QUEEN_CASTLE) {
        movePiece(to - 2, to + 1);
    } else if (flag == Mv::DOUBLE_PUSH) {
        int e = from + up;
        if (epCapturePossible(e, them)) ep_ = e;
    }

    castling_ &= zob().castleMask[from] & zob().castleMask[to];
    key_ ^= zob().castle[castling_];
    if (ep_ != NO_SQ) key_ ^= zob().epFile[fileIdx(ep_)];

    side_ = them;
    if (us == BLACK_SIDE) fullmove_++;
    history_.push_back(st);
}

void Position::unmakeMove() {
    const StateInfo st = history_.back();
    history_.pop_back();
    const Mv m = st.move;
    side_ ^= 1;
    const int us = side_, them = us ^ 1;
    const int from = m.from(), to = m.to(), flag = m.flag();
    const int up = us == WHITE_SIDE ? 8 : -8;

    if (m.isPromotion()) {
        removePiece(to);
        putPiece(pieceCode(us, PAWN_K), to);
    }
    movePiece(to, from);
    if (flag == Mv::KING_CASTLE) movePiece(to - 1, to + 1);
    else if (flag == Mv::QUEEN_CASTLE) movePiece(to + 1, to - 2);

    if (st.captured != NO_PIECE_CODE) {
        if (flag == Mv::EP) putPiece(st.captured, to - up);
        else putPiece(st.captured, to);
    }
    (void)them;
    castling_ = st.castling;
    ep_ = st.ep;
    halfmove_ = st.halfmove;
    key_ = st.key;
    if (us == BLACK_SIDE) fullmove_--;
}

void Position::makeNullMove() {
    StateInfo st;
    st.key = key_;
    st.castling = castling_;
    st.ep = ep_;
    st.halfmove = halfmove_;
    st.move = NULL_MV;
    st.captured = NO_PIECE_CODE;
    if (ep_ != NO_SQ) key_ ^= zob().epFile[fileIdx(ep_)];
    key_ ^= zob().sideKey;
    ep_ = NO_SQ;
    halfmove_++;
    if (side_ == BLACK_SIDE) fullmove_++;
    side_ ^= 1;
    history_.push_back(st);
}

void Position::unmakeNullMove() {
    const StateInfo st = history_.back();
    history_.pop_back();
    side_ ^= 1;
    if (side_ == BLACK_SIDE) fullmove_--;
    castling_ = st.castling;
    ep_ = st.ep;
    halfmove_ = st.halfmove;
    key_ = st.key;
}

bool Position::isRepetition() const {
    int n = static_cast<int>(history_.size());
    for (int i = 2; i <= halfmove_ && i <= n; i += 2) {
        if (history_[n - i].key == key_) return true;
    }
    return false;
}

bool Position::isInsufficientMaterial() const {
    if (piecesOfKind(PAWN_K) | piecesOfKind(ROOK_K) | piecesOfKind(QUEEN_K)) return false;
    Bitboard minors = piecesOfKind(KNIGHT_K) | piecesOfKind(BISHOP_K);
    int n = popcount(minors);
    if (n <= 1) return true;
    if (piecesOfKind(KNIGHT_K) == 0) {
        Bitboard bishops = piecesOfKind(BISHOP_K);
        return (bishops & LIGHT_SQUARES_BB) == 0 || (bishops & DARK_SQUARES_BB) == 0;
    }
    return false;
}

bool Position::isDrawByRule() const {
    return halfmove_ >= 100 || isInsufficientMaterial();
}

uint64_t Position::perft(int depth) {
    MoveList ml;
    generate(ml, false);
    if (depth == 1) return static_cast<uint64_t>(ml.size());
    uint64_t total = 0;
    for (Mv m : ml) {
        makeMove(m);
        total += perft(depth - 1);
        unmakeMove();
    }
    return total;
}

std::string Position::toUci(Mv m) const {
    if (m.isNull()) return "0000";
    std::string s = squareName(m.from()) + squareName(m.to());
    if (m.isPromotion()) s += "nbrq"[m.promoKind() - KNIGHT_K];
    return s;
}

Mv Position::parseUci(const std::string& text) const {
    if (text.size() < 4) return NULL_MV;
    Square from = squareFromString(text.substr(0, 2));
    Square to = squareFromString(text.substr(2, 2));
    if (from == NO_SQUARE || to == NO_SQUARE) return NULL_MV;
    int promo = NO_KIND;
    if (text.size() >= 5) {
        switch (text[4]) {
            case 'n': promo = KNIGHT_K; break;
            case 'b': promo = BISHOP_K; break;
            case 'r': promo = ROOK_K; break;
            case 'q': promo = QUEEN_K; break;
            default: return NULL_MV;
        }
    }
    return findMove(from, to, promo);
}

Mv Position::findMove(int from, int to, int promoKind) const {
    MoveList ml;
    generate(ml, false);
    for (Mv m : ml) {
        if (m.from() != from || m.to() != to) continue;
        if (m.isPromotion() ? (m.promoKind() == promoKind) : (promoKind == NO_KIND)) return m;
    }
    return NULL_MV;
}

bool Position::givesCheck(Mv m) {
    makeMove(m);
    bool result = inCheck();
    unmakeMove();
    return result;
}

int Position::nonPawnMaterial(int side) const {
    return popcount(byKind_[side][KNIGHT_K]) * 320 + popcount(byKind_[side][BISHOP_K]) * 330
         + popcount(byKind_[side][ROOK_K]) * 500 + popcount(byKind_[side][QUEEN_K]) * 900;
}

}
