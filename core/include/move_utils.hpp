// move_utils.hpp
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
#include "chess_types.hpp"
#include "move.hpp"

namespace chess {

inline char promotionUciChar(PieceType t) {
    switch (t) {
        case PieceType::QUEEN:  return 'q';
        case PieceType::ROOK:   return 'r';
        case PieceType::BISHOP: return 'b';
        case PieceType::KNIGHT: return 'n';
        default: return '\0';
    }
}

inline std::string moveToUci(const Move& m) {
    std::string s = squareToString(m.from) + squareToString(m.to);
    char p = promotionUciChar(m.promotion);
    if (p) s += p;
    return s;
}

}
