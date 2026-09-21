// main.cpp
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
// Starter version: Player vs Player chess in the terminal.
// Type moves in SAN ("e4", "Nf3", "O-O") or plain coordinates ("e2e4").
// This is the foundation the rest of the platform (UCI engines, engine vs
// engine, hints, analysis) will plug into via IChessEngine — see
// engine_interface.hpp and builtin_engine.hpp for that groundwork.
#include <iostream>
#include <string>
#include "board.hpp"
#include "notation.hpp"
#include "terminal_ui.hpp"

using namespace chess;

namespace {

std::string colorName(Color c) { return c == Color::WHITE ? "White" : "Black"; }

// Checks whether any legal move exists and whether the side to move is in
// check, to report checkmate / stalemate at the end of the game.
enum class GameStatus { ONGOING, CHECKMATE, STALEMATE };

GameStatus evaluateStatus(const Board& board, const std::vector<Move>& legalMoves) {
    if (!legalMoves.empty()) return GameStatus::ONGOING;
    return board.isInCheck(board.sideToMove()) ? GameStatus::CHECKMATE : GameStatus::STALEMATE;
}

} // namespace

int main() {
    Board board;
    board.setStartPosition();

    std::cout << "=== Terminal Chess (starter version) ===\n";
    std::cout << "Enter moves in SAN (e4, Nf3, O-O) or coordinates (e2e4).\n";
    std::cout << "Type 'quit' to exit, 'fen' to print the current FEN.\n";

    while (true) {
        std::vector<Move> legalMoves = board.generateLegalMoves();

        // Mark check/mate flags on each legal move so SAN prints "+"/"#" correctly.
        for (Move& m : legalMoves) {
            UndoInfo undo;
            Board scratch = board;
            scratch.makeMove(m, undo);
            Color opponent = scratch.sideToMove();
            if (scratch.isInCheck(opponent)) {
                bool opponentHasMoves = !scratch.generateLegalMoves().empty();
                m.givesCheck = true;
                m.givesCheckmate = !opponentHasMoves;
            }
        }

        ui::printBoard(board, true);

        GameStatus status = evaluateStatus(board, legalMoves);
        if (status == GameStatus::CHECKMATE) {
            std::cout << colorName(opposite(board.sideToMove())) << " wins by checkmate!\n";
            break;
        }
        if (status == GameStatus::STALEMATE) {
            std::cout << "Draw by stalemate.\n";
            break;
        }
        if (board.isInCheck(board.sideToMove())) {
            std::cout << colorName(board.sideToMove()) << " is in check.\n";
        }

        std::cout << colorName(board.sideToMove()) << " to move: ";
        std::string input;
        if (!std::getline(std::cin, input)) break;

        if (input == "quit") break;
        if (input == "fen") {
            std::cout << board.toFEN() << "\n";
            continue;
        }
        if (input.empty()) continue;

        auto matched = parseUserMove(input, legalMoves, board);
        if (!matched) {
            std::cout << "Illegal or unrecognized move: \"" << input << "\". Try again.\n";
            continue;
        }

        UndoInfo undo; // discarded; we're committing to this move
        board.makeMove(*matched, undo);
    }

    std::cout << "Game over.\n";
    return 0;
}
