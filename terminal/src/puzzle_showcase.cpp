// puzzle_showcase.cpp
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
#include "puzzle_showcase.hpp"
#include "bb_position.hpp"

namespace chess::puzzle {

using namespace chess::bb;

std::optional<MateShowcase> makeMateShowcase(std::mt19937_64& rng) {
    for (int attempt = 0; attempt < 400; attempt++) {
        Position pos;
        pos.setStart();
        int plies = 14 + static_cast<int>(rng() % 50);
        bool dead = false;
        for (int i = 0; i < plies; i++) {
            MoveList ml;
            pos.generate(ml, false);
            if (ml.size() == 0) { dead = true; break; }
            Mv pick = ml.moves[rng() % ml.size()];
            for (int tries = 0; tries < 3 && !pick.isCapture() && !pos.givesCheck(pick); tries++) {
                Mv alt = ml.moves[rng() % ml.size()];
                if (alt.isCapture() || pos.givesCheck(alt)) { pick = alt; break; }
            }
            pos.makeMove(pick);
            if (i >= 12 && pos.hasLegalMove() && !pos.isRepetition()) {
                MoveList mine;
                pos.generate(mine, false);
                for (Mv m : mine) {
                    pos.makeMove(m);
                    bool mate = pos.isCheckmate();
                    pos.unmakeMove();
                    if (mate && pos.pieceCount() >= 10) {
                        MateShowcase s;
                        s.fenBefore = pos.fen();
                        s.mateMoveUci = pos.toUci(m);
                        return s;
                    }
                }
            }
        }
        (void)dead;
    }
    return std::nullopt;
}

}
