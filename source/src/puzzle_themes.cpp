// puzzle_themes.cpp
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
#include "puzzle_themes.hpp"
#include "bb_position.hpp"
#include "bb_eval.hpp"

namespace chess::puzzle {

using namespace chess::bb;

namespace {

int valueOf(int kind) { return kind == KING_K ? 20000 : kindValue(kind); }

Bitboard attacksFrom(const Position& p, int sq) {
    int code = p.pieceOn(sq);
    if (code == NO_PIECE_CODE) return 0;
    int kind = kindOfCode(code);
    if (kind == PAWN_K) return attacks::pawn(sideOfCode(code), sq);
    return attacks::ofKind(kind, sq, p.occupied());
}

int relativeRank(int side, int sq) { return side == WHITE_SIDE ? rankIdx(sq) : 7 - rankIdx(sq); }

bool laterCapture(const std::vector<Mv>& mvs, size_t afterIndex, int square) {
    for (size_t j = afterIndex + 2; j < mvs.size(); j += 2) {
        if (mvs[j].isCapture() && mvs[j].to() == square) return true;
    }
    return false;
}

bool laterCaptureOfKind(const std::vector<Position>& states, const std::vector<Mv>& mvs, size_t afterIndex, int kind) {
    for (size_t j = afterIndex + 2; j < mvs.size(); j += 2) {
        if (!mvs[j].isCapture()) continue;
        int victim = mvs[j].isEnPassant() ? PAWN_K : kindOfCode(states[j].pieceOn(mvs[j].to()));
        if (victim == kind) return true;
    }
    return false;
}

bool anyLaterCapture(const std::vector<Mv>& mvs, size_t afterIndex) {
    for (size_t j = afterIndex + 2; j < mvs.size(); j += 2) if (mvs[j].isCapture()) return true;
    return false;
}

}

uint64_t detectThemes(const std::string& fen, const std::vector<std::string>& moves, const ThemeContext& ctx) {
    Position pos;
    if (!pos.setFen(fen) || moves.size() < 2) return 0;

    std::vector<Position> states;
    std::vector<Mv> mvs;
    states.push_back(pos);
    for (const std::string& uci : moves) {
        Mv m = pos.parseUci(uci);
        if (m.isNull()) return 0;
        mvs.push_back(m);
        pos.makeMove(m);
        states.push_back(pos);
    }

    const int solver = states[1].side();
    const int them = solver ^ 1;
    const int solverMoves = static_cast<int>(moves.size()) / 2;
    const Position& finalPos = states.back();
    const bool mate = finalPos.isCheckmate();
    uint64_t t = 0;
    auto add = [&t](Theme th) { t |= themeBit(th); };

    if (mate) {
        add(Theme::Mate);
        if (solverMoves >= 1 && solverMoves <= 5) add(static_cast<Theme>(static_cast<int>(Theme::MateIn1) + solverMoves - 1));
        int ksq = finalPos.kingSquare(finalPos.side());
        int loser = finalPos.side();
        Bitboard chk = finalPos.checkers();
        Bitboard adjacent = attacks::king(ksq);
        bool boxedIn = (adjacent & ~finalPos.pieces(loser)) == 0;
        int backRank = loser == WHITE_SIDE ? 0 : 7;
        if (!moreThanOne(chk) && rankIdx(ksq) == backRank) {
            int fr = loser == WHITE_SIDE ? 1 : 6;
            bool slider = (chk & (finalPos.pieces(solver, ROOK_K) | finalPos.pieces(solver, QUEEN_K))) != 0;
            if (slider && rankIdx(lsb(chk)) == backRank && (adjacent & rankBB(fr) & ~finalPos.pieces(loser)) == 0) add(Theme::BackRankMate);
        }
        if (!moreThanOne(chk) && boxedIn && (chk & finalPos.pieces(solver, KNIGHT_K))) add(Theme::SmotheredMate);
        if (fileIdx(ksq) >= 5) add(Theme::KingsideAttack);
        else if (fileIdx(ksq) <= 2) add(Theme::QueensideAttack);
    }

    const int startMaterial = materialBalance(states[1], solver);
    int minMaterial = startMaterial;
    for (size_t i = 3; i < states.size(); i += 2) minMaterial = std::min(minMaterial, materialBalance(states[i], solver));
    if (minMaterial <= startMaterial - 200) add(Theme::Sacrifice);

    for (size_t i = 1; i < mvs.size(); i += 2) {
        const Position& before = states[i];
        const Position& after = states[i + 1];
        const Mv m = mvs[i];
        const int from = m.from(), to = m.to();
        const int kind = kindOfCode(before.pieceOn(from));
        const Bitboard theirs = after.pieces(them);
        const bool check = after.inCheck();

        if (m.isPromotion()) {
            add(Theme::Promotion);
            if (m.promoKind() != QUEEN_K) add(Theme::UnderPromotion);
        }
        if (m.isEnPassant()) add(Theme::EnPassant);
        if (m.isCastle()) add(Theme::Castling);
        if (kind == PAWN_K && relativeRank(solver, to) >= 6) add(Theme::AdvancedPawn);
        if (popcount(after.checkers()) >= 2) add(Theme::DoubleCheck);
        if (i <= 3 && m.isCapture() && to == (solver == WHITE_SIDE ? 53 : 13)) add(Theme::AttackingF2F7);

        if (kind != KING_K && !m.isCastle()) {
            const int movedKind = kindOfCode(after.pieceOn(to));
            Bitboard att = attacksFrom(after, to) & theirs;
            int count = 0;
            Bitboard scan = att;
            while (scan) {
                int tsq = popLsb(scan);
                int tk = kindOfCode(after.pieceOn(tsq));
                if (tk == KING_K) count++;
                else if (valueOf(tk) > valueOf(movedKind)) count++;
                else if (tk != PAWN_K && after.attackersTo(tsq, them, after.occupied()) == 0) count++;
            }
            if (count >= 2) {
                Bitboard recapturers = after.attackersTo(to, them, after.occupied());
                bool lowAttacker = false;
                Bitboard rc = recapturers;
                while (rc) {
                    int rsq = popLsb(rc);
                    if (valueOf(kindOfCode(after.pieceOn(rsq))) < valueOf(movedKind)) lowAttacker = true;
                }
                bool defended = after.attackersTo(to, solver, after.occupied()) != 0;
                if ((!lowAttacker && (recapturers == 0 || defended)) || check) add(Theme::Fork);
            }
        }

        Bitboard sliders = (before.pieces(solver, BISHOP_K) | before.pieces(solver, ROOK_K) | before.pieces(solver, QUEEN_K)) & ~bit(from);
        while (sliders) {
            int ssq = popLsb(sliders);
            if (!(after.pieces(solver) & bit(ssq))) continue;
            int sk = kindOfCode(after.pieceOn(ssq));
            Bitboard attBefore = attacks::ofKind(sk, ssq, before.occupied());
            Bitboard attAfter = attacks::ofKind(sk, ssq, after.occupied());
            Bitboard fresh = (attAfter & ~attBefore) & theirs;
            while (fresh) {
                int fsq = popLsb(fresh);
                int fk = kindOfCode(after.pieceOn(fsq));
                if (fk == KING_K || valueOf(fk) >= 300) add(Theme::DiscoveredAttack);
            }
        }

        Bitboard pinsBefore = before.pinnedPieces(them);
        Bitboard pinsAfter = after.pinnedPieces(them);
        if ((pinsBefore & bit(to)) && m.isCapture()) add(Theme::Pin);
        else if ((pinsAfter & ~pinsBefore) && (anyLaterCapture(mvs, i) || mate)) add(Theme::Pin);
        else if ((attacksFrom(after, to) & pinsAfter) && laterCapture(mvs, i, lsb(attacksFrom(after, to) & pinsAfter))) add(Theme::Pin);

        if (kind == BISHOP_K || kind == ROOK_K || kind == QUEEN_K) {
            Bitboard fronts = attacksFrom(after, to) & theirs;
            while (fronts) {
                int fsq = popLsb(fronts);
                int fk = kindOfCode(after.pieceOn(fsq));
                if (!(attacks::line(to, fsq) & ~(bit(to)))) continue;
                Bitboard ray = attacks::ofKind(kind, to, after.occupied() & ~bit(fsq)) & attacks::line(to, fsq)
                             & ~attacks::between(to, fsq) & ~bit(fsq) & ~bit(to);
                Bitboard behind = ray & theirs;
                if (!behind) continue;
                int bsq = lsb(behind);
                int bk = kindOfCode(after.pieceOn(bsq));
                if (valueOf(fk) > valueOf(bk) && laterCapture(mvs, i, bsq)) add(Theme::Skewer);
            }
        }

        if (i == 1 && m.isCapture() && !m.isEnPassant()) {
            int vk = kindOfCode(before.pieceOn(to));
            if (vk != PAWN_K && valueOf(vk) >= 300 && after.attackersTo(to, them, after.occupied()) == 0) add(Theme::HangingPiece);
        }

        if (i == 1 && m.isCapture()) {
            Bitboard defended = attacksFrom(before, to) & before.pieces(them);
            defended &= ~bit(to);
            while (defended) {
                int ysq = popLsb(defended);
                if (laterCapture(mvs, i, ysq)) add(Theme::CapturingDefender);
            }
        }

        if (!m.isCapture() && !m.isPromotion() && !m.isCastle() && !check && !after.isCheckmate()) {
            Bitboard newThreat = attacksFrom(after, to) & theirs & ~after.pieces(them, PAWN_K) & ~attacksFrom(before, from);
            Bitboard discovered = 0;
            Bitboard sl = (before.pieces(solver, BISHOP_K) | before.pieces(solver, ROOK_K) | before.pieces(solver, QUEEN_K)) & ~bit(from);
            while (sl) {
                int ssq = popLsb(sl);
                if (!(after.pieces(solver) & bit(ssq))) continue;
                int sk = kindOfCode(after.pieceOn(ssq));
                discovered |= (attacks::ofKind(sk, ssq, after.occupied()) & ~attacks::ofKind(sk, ssq, before.occupied())) & theirs;
            }
            if (!newThreat && !discovered && solverMoves >= 2) add(Theme::QuietMove);
        }

        if (!after.inCheck() && !mate) {
            MoveList replies;
            after.generate(replies, false);
            Bitboard attackedBySolver = 0;
            Bitboard sp = after.pieces(solver);
            while (sp) {
                int psq = popLsb(sp);
                attackedBySolver |= attacksFrom(after, psq);
            }
            Bitboard cand = attackedBySolver & theirs & ~after.pieces(them, PAWN_K) & ~after.pieces(them, KING_K);
            while (cand) {
                int ysq = popLsb(cand);
                int yk = kindOfCode(after.pieceOn(ysq));
                if (valueOf(yk) < 300) continue;
                bool escapes = false;
                for (Mv r : replies) {
                    if (r.from() != ysq) continue;
                    if (after.attackersTo(r.to(), solver, after.occupied() & ~bit(ysq)) == 0) escapes = true;
                    else if (r.isCapture() && valueOf(kindOfCode(after.pieceOn(r.to()))) >= valueOf(yk)) escapes = true;
                }
                if (!escapes && laterCaptureOfKind(states, mvs, i, yk)) add(Theme::TrappedPiece);
            }
        }

        if (i >= 3) {
            const Mv reply = mvs[i - 1];
            const Position& beforeReply = states[i - 1];
            if (m.isCapture() && !m.isEnPassant()) {
                int victimSq = to;
                int rpiece = beforeReply.pieceOn(reply.from());
                bool forced = beforeReply.inCheck() || reply.isCapture();
                if (forced && rpiece != NO_PIECE_CODE && !(reply.to() == victimSq)) {
                    Bitboard defendedBefore = attacksFrom(beforeReply, reply.from());
                    Bitboard defendedAfter = attacksFrom(before, reply.to());
                    if ((defendedBefore & bit(victimSq)) && !(defendedAfter & bit(victimSq))
                        && after.attackersTo(victimSq, them, after.occupied()) == 0) add(Theme::Deflection);
                }
            }
            if (reply.isCapture() && !m.isCapture() && (check || m.isPromotion())) {
                MoveList mine;
                before.generate(mine, false);
                bool couldRecapture = false;
                for (Mv x : mine) if (x.isCapture() && x.to() == reply.to()) couldRecapture = true;
                if (couldRecapture) add(Theme::Intermezzo);
            } else if (reply.isCapture() && m.isCapture() && m.to() != reply.to()) {
                MoveList mine;
                before.generate(mine, false);
                bool couldRecapture = false;
                for (Mv x : mine) if (x.isCapture() && x.to() == reply.to()) couldRecapture = true;
                if (couldRecapture) add(Theme::Intermezzo);
            }
        }
    }

    {
        const Position& base = states[1];
        int npm = base.nonPawnMaterial(WHITE_SIDE) + base.nonPawnMaterial(BLACK_SIDE);
        bool endgame = npm <= 2600;
        if (endgame) {
            add(Theme::Endgame);
            int n = popcount(base.piecesOfKind(KNIGHT_K)), b = popcount(base.piecesOfKind(BISHOP_K));
            int r = popcount(base.piecesOfKind(ROOK_K)), q = popcount(base.piecesOfKind(QUEEN_K));
            if (n + b + r + q == 0) add(Theme::PawnEndgame);
            else if (b + n + q == 0) add(Theme::RookEndgame);
            else if (n + r + q == 0) add(Theme::BishopEndgame);
            else if (b + r + q == 0) add(Theme::KnightEndgame);
            else if (n + b + r == 0) add(Theme::QueenEndgame);
        } else if (base.fullmoveNumber() <= 12 && base.pieceCount() >= 28) {
            add(Theme::Opening);
        } else {
            add(Theme::Middlegame);
        }
    }

    if (ctx.equalityKind) add(Theme::Equality);
    else if (mate || ctx.finalScoreCp >= 600) add(Theme::Crushing);
    else add(Theme::Advantage);

    if (solverMoves == 1) add(Theme::OneMove);
    else if (solverMoves == 2) add(Theme::Short);
    else if (solverMoves == 3) add(Theme::Long);
    else add(Theme::VeryLong);

    return t;
}

}
