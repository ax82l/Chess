// notation.cpp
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
#include "notation.hpp"
#include <algorithm>
#include <cctype>

namespace chess {

std::string moveToSAN(const Board& board, const Move& move, const std::vector<Move>& legalMoves) {
    if (move.isCastleKingside) return "O-O";
    if (move.isCastleQueenside) return "O-O-O";

    std::string san;
    bool isPawn = move.movedPiece == PieceType::PAWN;

    if (!isPawn) {
        san += pieceToChar(move.movedPiece);

        // Disambiguation: if another legal move by the same piece type also
        // lands on the same square, we need to specify file and/or rank.
        bool sameFile = false, sameRank = false, ambiguous = false;
        for (const Move& other : legalMoves) {
            if (other.to == move.to && other.movedPiece == move.movedPiece && other.from != move.from) {
                ambiguous = true;
                if (fileOf(other.from) == fileOf(move.from)) sameFile = true;
                if (rankOf(other.from) == rankOf(move.from)) sameRank = true;
            }
        }
        if (ambiguous) {
            if (!sameFile) san += static_cast<char>('a' + fileOf(move.from));
            else if (!sameRank) san += static_cast<char>('1' + rankOf(move.from));
            else san += squareToString(move.from); // both clash, need full square
        }
    } else if (move.isCapture()) {
        san += static_cast<char>('a' + fileOf(move.from)); // pawn captures show origin file
    }

    if (move.isCapture()) san += 'x';
    san += squareToString(move.to);

    if (move.promotion != PieceType::NONE) {
        san += '=';
        san += pieceToChar(move.promotion);
    }

    if (move.givesCheckmate) san += '#';
    else if (move.givesCheck) san += '+';

    return san;
}

std::optional<Move> parseUserMove(const std::string& rawInput, const std::vector<Move>& legalMoves,
                                    const Board& board) {
    // Strip whitespace and check/mate decorations the user might type.
    std::string input = rawInput;
    input.erase(std::remove_if(input.begin(), input.end(), ::isspace), input.end());
    while (!input.empty() && (input.back() == '+' || input.back() == '#')) input.pop_back();

    if (input.empty()) return std::nullopt;

    // Castling
    std::string upper = input;
    std::transform(upper.begin(), upper.end(), upper.begin(), ::toupper);
    if (upper == "O-O" || upper == "0-0") {
        for (const Move& m : legalMoves) if (m.isCastleKingside) return m;
        return std::nullopt;
    }
    if (upper == "O-O-O" || upper == "0-0-0") {
        for (const Move& m : legalMoves) if (m.isCastleQueenside) return m;
        return std::nullopt;
    }

    // Also accept plain coordinate notation like "e2e4" or "e7e8q" as a
    // convenient fallback alongside SAN.
    if ((input.size() == 4 || input.size() == 5) &&
        islower(static_cast<unsigned char>(input[0])) && isdigit(static_cast<unsigned char>(input[1])) &&
        islower(static_cast<unsigned char>(input[2])) && isdigit(static_cast<unsigned char>(input[3]))) {
        Square from = squareFromString(input.substr(0, 2));
        Square to = squareFromString(input.substr(2, 2));
        PieceType promo = PieceType::NONE;
        if (input.size() == 5) promo = charToPieceType(input[4]);
        for (const Move& m : legalMoves) {
            if (m.from == from && m.to == to && (promo == PieceType::NONE || m.promotion == promo)) {
                return m;
            }
        }
        // fall through to SAN matching in case it looked like coords but wasn't
    }

    // --- Full SAN matching ---
    // Generate the SAN for every legal move and compare against user input.
    // This is simple and robust: it reuses moveToSAN so both directions stay
    // in sync, and tolerates the user typing "Nf3" vs "Ngf3" etc. loosely.
    for (const Move& m : legalMoves) {
        std::string san = moveToSAN(board, m, legalMoves);
        std::string sanNoCheck = san;
        while (!sanNoCheck.empty() && (sanNoCheck.back() == '+' || sanNoCheck.back() == '#'))
            sanNoCheck.pop_back();
        if (sanNoCheck == input) return m;
    }

    // Loose fallback: strip an optional leading piece letter and "x", compare
    // destination squares only when the piece type + destination uniquely match
    // (handles input like "Nf3" typed without full disambiguation care).
    PieceType wantPiece = PieceType::PAWN;
    std::string rest = input;
    if (!rest.empty() && isupper(static_cast<unsigned char>(rest[0])) && rest[0] != 'O') {
        wantPiece = charToPieceType(rest[0]);
        rest = rest.substr(1);
    }
    rest.erase(std::remove(rest.begin(), rest.end(), 'x'), rest.end());
    PieceType promo = PieceType::NONE;
    auto eqPos = rest.find('=');
    if (eqPos != std::string::npos) {
        promo = charToPieceType(rest[eqPos + 1]);
        rest = rest.substr(0, eqPos);
    }
    if (rest.size() >= 2) {
        Square to = squareFromString(rest.substr(rest.size() - 2));
        std::vector<Move> candidates;
        for (const Move& m : legalMoves) {
            if (m.to == to && m.movedPiece == wantPiece &&
                (promo == PieceType::NONE || m.promotion == promo)) {
                candidates.push_back(m);
            }
        }
        if (candidates.size() == 1) return candidates[0];
    }

    return std::nullopt;
}

void annotateCheckFlags(const Board& board, std::vector<Move>& legalMoves) {
    for (Move& m : legalMoves) {
        Board scratch = board;
        UndoInfo undo;
        scratch.makeMove(m, undo);
        Color opponent = scratch.sideToMove();
        if (scratch.isInCheck(opponent)) {
            m.givesCheck = true;
            m.givesCheckmate = scratch.generateLegalMoves().empty();
        }
    }
}

} // namespace chess
