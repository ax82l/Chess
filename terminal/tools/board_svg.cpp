// board_svg.cpp - writes an animated SVG: mate-in-1 puzzles, then an engine match.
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
#include "notation.hpp"
#include "move_utils.hpp"
#include "puzzle_showcase.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <fstream>
#include <iterator>
#include <cctype>
#include <iostream>
#include <sstream>
#include <vector>
#include <random>

using namespace chess;

// Piece outlines from Noto Sans Symbols (SIL Open Font License 1.1), the glyphs
// the Android app draws, placed in a 45x45 square the way BoardView places them.
static const char* kPieces[] = {
    "M24.5 13.6Q26.7 14.2 27.9 15.7Q29 17.1 29 19Q29 21.5 26.6 23Q29.9 24.2 31.9 27.3Q33.8 30.5 33.8 34.7V36H11.2V34.7Q11.2 30.5 13.1 27.3Q15.1 24.2 18.4 23Q16 21.5 16 19Q16 17.1 17.1 15.7Q18.3 14.2 20.5 13.6Q19.8 13.3 19.3 12.7Q18.9 12.1 18.9 11.2Q18.9 10.1 19.9 9.5Q20.8 8.8 22.5 8.8Q24.2 8.8 25.1 9.5Q26.1 10.1 26.1 11.2Q26.1 12.1 25.7 12.7Q25.2 13.3 24.5 13.6ZM13.1 33.8H14.3V33.3Q14.4 30.2 15.3 28.3Q16.2 26.4 17.8 25.3Q15.6 26 14.3 28.1Q13.1 30.2 13.1 32.9ZM19.1 21.7Q18.6 21.1 18.4 20.4Q18.2 19.7 18.2 18.8Q18.2 17.5 18.7 16.6Q19.2 15.6 20.3 14.9Q19.4 15 18.3 16.1Q17.3 17.2 17.3 18.8Q17.3 19.8 17.9 20.7Q18.4 21.5 19.1 21.7ZM20.5 12.8Q20 12.4 20 11.4Q20 10.2 21.1 9.6Q20.7 9.6 20.2 10.1Q19.6 10.7 19.6 11.4Q19.6 11.9 19.9 12.4Q20.2 12.8 20.5 12.8Z",
    "M22.3 23.8Q22.3 24.1 21.8 24.6Q21.3 25.2 20.6 25.4Q19.9 25.6 18.2 25.7Q17.3 26.3 16.3 27.7Q15.2 29.2 14.3 29.2Q12.5 29.2 12 28.4L10.2 25.6Q10.7 24.7 11.4 22.8Q12 20.9 12.6 20.2Q13.3 19.4 13.7 17.8Q14.1 16.3 14.6 15.5Q15 14.7 16.5 13.9Q16.9 12.9 16.9 11.7Q16.9 10.6 16.6 9.4H17.4Q19.3 10.2 19.7 12L20 11.9Q20.2 11.3 20.2 9.1Q20.2 8.6 20.2 8.4H21.4Q22.5 9 23.2 10.2Q23.8 11.3 23.8 12.7Q27.1 13.7 29.9 16.9Q32.7 20.1 33.7 25.1Q34.7 30 34.7 35.7V36H16.6Q16.6 34.2 17 32.7Q17.4 31.2 18 30.5Q18.5 29.8 20.4 27.9Q22.3 25.9 22.5 25V23.8ZM15.2 23.4Q14.2 23.5 13.6 24Q13 24.4 12.8 25.2Q12.9 25.5 13.2 25.7Q13.6 25.9 13.8 26Q13.9 25.5 14.3 24.8Q14.6 24.1 15.4 23.6ZM19.2 17.5 19.5 17.5V17.2L18.5 16.9Q18 16.8 17.5 16.8Q17 16.8 16.6 17Q16.2 17.2 16.2 17.6V17.8L16.2 18Q16.5 18.2 17.4 18.2Q17.9 18.2 18.3 17.9Q18.6 17.5 19.2 17.5ZM25.6 16.3Q27.9 18.2 29 20.8Q30.1 23.4 30.1 28.9Q30.1 31.6 29.9 33.6H32.3Q32.3 29.4 31.6 25.6Q30.9 21.8 29.3 19.5Q27.7 17.1 26 16Z",
    "M24.5 11.3Q24.5 11.9 24.2 12.4Q24 12.8 23.5 13.1Q26.4 14.7 28 16.9Q29.7 19 29.7 21.3Q29.7 23.2 28.9 24.6Q28.2 26 27 26.8L28.3 30.1L28.4 30.5Q28.4 31.3 27.3 31.7Q26.2 32.2 24.2 32.3V32.4Q24.2 32.8 24.6 32.9Q25 33.1 26 33.1H31.1Q32.3 33.1 33.4 33.4Q34.4 33.8 35 34.3L35 37.8H34.1Q33.9 36.2 31.4 36.2H24.6Q23 36.2 22.5 35.2Q22 36.2 20.4 36.2H13.6Q11.2 36.2 10.9 37.8H10L10 34.3Q10.6 33.8 11.6 33.4Q12.7 33.1 13.9 33.1H19Q20 33.1 20.4 32.9Q20.8 32.8 20.8 32.4V32.3Q16.7 32 16.7 30.5Q16.7 30.3 16.8 30.1L18 26.8Q16.8 26 16 24.5Q15.3 23 15.3 21.3Q15.3 19 17 16.9Q18.6 14.7 21.5 13.1Q21 12.8 20.8 12.4Q20.5 11.9 20.5 11.3Q20.5 10.5 21.1 9.9Q21.7 9.3 22.5 9.3Q23.4 9.3 23.9 9.9Q24.5 10.5 24.5 11.3ZM23.5 11.3Q23.5 10.9 23.2 10.6Q22.9 10.3 22.5 10.3Q22.1 10.3 21.8 10.6Q21.5 10.9 21.5 11.3Q21.5 11.8 21.8 12.1Q22.1 12.4 22.5 12.4Q22.9 12.4 23.2 12.1Q23.5 11.8 23.5 11.3ZM23.1 17.9V15H21.9V17.9H19V19.1H21.9V25.5H23.1V19.1H26V17.9ZM22.2 28Q21.1 28 19.5 27.7L19 29.1Q20.1 28.7 22.5 28.7Q24.9 28.7 26 29.1L25.5 27.7Q23.9 28 22.8 28ZM22.5 31.1Q24.4 31.1 25.4 30.9Q26.3 30.7 26.3 30.5Q26.3 30.2 25.3 30Q24.2 29.8 22.5 29.8Q20.7 29.8 19.7 30Q18.7 30.2 18.7 30.5Q18.7 30.7 19.6 30.9Q20.5 31.1 22.5 31.1ZM21.6 32.3Q21.6 33.3 21 33.8Q20.5 34.3 19.5 34.3H14Q11.7 34.3 11 35.2L11 36Q11.3 35.5 12.2 35.3Q13 35 14.1 35H20Q20.8 35 21.3 34.5Q21.7 34 21.8 33.2L21.8 32.3ZM23.2 32.3 23.2 33.2Q23.3 34 23.7 34.5Q24.2 35 25 35H30.9Q32 35 32.8 35.3Q33.7 35.5 34 36L34 35.2Q33.3 34.3 31 34.3H25.5Q24.5 34.3 24 33.8Q23.4 33.3 23.4 32.3Z",
    "M25.4 10.3V11.2H27.6V10.1H32V14.4H30.5L29.1 16.9V27.8L30.5 30.3H32V32.7H34.2V36H10.8V32.7H13V30.3H14.5L15.9 27.8V16.9L14.5 14.4H13V10.1H17.4V11.2H19.6V10.3ZM11.9 34.8H33.1V34H11.9ZM14.1 32.4H30.9V31.6H14.1ZM16.2 15.7H28.8L29.2 14.9H15.8ZM15.7 29.9H29.3L28.9 29.2H16.1ZM14.1 12.8V13.6H30.9V12.8Z",
    "M15.4 27.5 12.1 17.3Q11.8 17.4 11.4 17.4Q10.4 17.4 9.7 16.7Q9 16 9 14.9Q9 13.9 9.7 13.2Q10.4 12.5 11.5 12.5Q12.5 12.5 13.2 13.2Q13.9 13.9 13.9 15Q13.9 15.6 13.6 16.2Q13.3 16.7 12.8 17L17.5 25L16.5 14.5H16.4Q15.5 14.5 14.7 13.8Q14 13 14 12Q14 11 14.7 10.3Q15.4 9.5 16.4 9.5Q17.4 9.5 18.2 10.2Q18.9 10.9 18.9 12Q18.9 12.8 18.5 13.4Q18.1 14 17.3 14.3L20.7 24.6L22.1 13.3Q21.2 13.1 20.6 12.5Q20 11.8 20 10.8Q20 9.8 20.8 9.1Q21.5 8.4 22.5 8.4Q23.5 8.4 24.2 9.1Q25 9.8 25 10.8Q25 11.8 24.4 12.4Q23.8 13.1 22.9 13.3L24.3 24.6L27.7 14.3Q26.9 14 26.5 13.4Q26.1 12.8 26.1 12Q26.1 10.9 26.8 10.2Q27.6 9.5 28.6 9.5Q29.6 9.5 30.3 10.3Q31 11 31 12Q31 13 30.3 13.7Q29.5 14.5 28.6 14.5H28.5L27.5 25L32.2 17Q31.7 16.7 31.4 16.2Q31.1 15.6 31.1 15Q31.1 13.9 31.8 13.2Q32.5 12.5 33.5 12.5Q34.6 12.5 35.3 13.2Q36 13.9 36 14.9Q36 16 35.3 16.7Q34.6 17.4 33.6 17.4Q33.2 17.4 32.9 17.3L29.6 27.5H29.6L29.7 35.1Q29.7 36.1 27.8 36.7Q25.8 37.2 22.5 37.2Q19.2 37.2 17.2 36.7Q15.3 36.1 15.3 35.1ZM28.6 31.9V31.3Q27.9 31 26 30.8Q24 30.5 22.5 30.5Q21 30.5 19.1 30.8Q17.1 31 16.5 31.3V31.9Q18.7 31.2 22.5 31.2Q24 31.2 25.7 31.4Q27.4 31.5 28.6 31.9ZM28.5 29.7V29.1Q27.9 28.8 25.9 28.6Q24 28.4 22.5 28.4Q21 28.4 19 28.6Q17.1 28.8 16.5 29.1V29.7Q18.8 29 22.5 29Q24.1 29 25.7 29.2Q27.4 29.4 28.5 29.7ZM28.6 34V33.4Q27.9 33.2 26 32.9Q24.1 32.7 22.5 32.7Q21 32.7 19 32.9Q17.1 33.2 16.4 33.4V34Q17.4 33.7 19.1 33.5Q20.7 33.3 22.5 33.3Q24.2 33.3 25.9 33.5Q27.6 33.7 28.6 34ZM11.7 14.7Q11.7 14.3 11.4 14Q11.2 13.7 10.8 13.7Q10.4 13.7 10.2 14Q9.9 14.3 9.9 14.7Q9.9 15 10.2 15.3Q10.4 15.6 10.8 15.6Q11.2 15.6 11.4 15.3Q11.7 15 11.7 14.7ZM16.7 11.7Q16.7 11.4 16.5 11.1Q16.2 10.8 15.8 10.8Q15.5 10.8 15.2 11.1Q14.9 11.4 14.9 11.7Q14.9 12.1 15.2 12.4Q15.5 12.6 15.8 12.6Q16.2 12.6 16.5 12.4Q16.7 12.1 16.7 11.7ZM22.8 10.6Q22.8 10.2 22.5 9.9Q22.2 9.7 21.9 9.7Q21.5 9.7 21.2 9.9Q20.9 10.2 20.9 10.6Q20.9 11 21.2 11.2Q21.5 11.5 21.9 11.5Q22.2 11.5 22.5 11.2Q22.8 11 22.8 10.6ZM28.8 11.7Q28.8 11.4 28.5 11.1Q28.3 10.8 27.9 10.8Q27.5 10.8 27.3 11.1Q27 11.4 27 11.7Q27 12.1 27.3 12.4Q27.5 12.6 27.9 12.6Q28.3 12.6 28.5 12.4Q28.8 12.1 28.8 11.7ZM33.8 14.7Q33.8 14.3 33.5 14Q33.3 13.7 32.9 13.7Q32.5 13.7 32.3 14Q32 14.3 32 14.7Q32 15 32.3 15.3Q32.5 15.6 32.9 15.6Q33.3 15.6 33.5 15.3Q33.8 15 33.8 14.7Z",
    "M20.4 10.2H21.9V8.9H23.1V10.2H24.6V11H23.1V13.1Q24.8 13.4 24.8 14.8L24.7 17.1Q26.4 15.4 28.8 15.4Q30.8 15.4 32 16.7Q33.2 18.1 33.2 20.3Q33.2 21.8 32.3 23.7Q31.4 25.5 29.2 27.8L29.7 35.1Q29.7 36.1 27.8 36.7Q25.8 37.2 22.5 37.2Q19.2 37.2 17.2 36.7Q15.3 36.1 15.3 35.1L15.8 27.8Q11.8 23.6 11.8 20.3Q11.8 18.1 13 16.7Q14.2 15.4 16.2 15.4Q18.6 15.4 20.3 17.1L20.2 14.7Q20.2 13.4 21.9 13.1V11H20.4ZM23.3 25.3V26.6Q24.1 26.6 25.5 26.7Q26.9 26.9 28 27.1Q29.6 25.5 30.6 23.7Q31.6 21.8 31.6 20.5Q31.6 18.9 30.9 17.9Q30.1 16.9 28.7 16.9Q26.4 16.9 24.8 19.6Q23.3 22.3 23.3 25.3ZM17 27.1Q19.7 26.6 21.8 26.6V25.4Q21.8 22.3 20.2 19.6Q18.6 16.9 16.3 16.9Q14.9 16.9 14.2 17.8Q13.4 18.8 13.4 20.5Q13.4 21.8 14.4 23.7Q15.4 25.5 17 27.1ZM17 32.5 17 33.4Q18.9 32.8 22.5 32.8Q26.2 32.8 28.1 33.4L28 32.5Q27 32.2 25.5 32Q24 31.7 22.5 31.7Q21.1 31.7 19.5 32Q18 32.2 17 32.5ZM17.3 29.6 17.2 30.6Q17.7 30.4 19.3 30.2Q20.9 30 22.5 30Q24 30 25.6 30.2Q27.2 30.4 27.8 30.6L27.8 29.6Q25.4 29 22.5 29Q19.6 29 17.3 29.6ZM22.5 20.8Q22.9 19.4 23.5 18.6V15.2Q23.5 14.5 23.2 14.3Q23 14 22.5 14Q21.5 14 21.5 15.2V18.6Q22 19.4 22.5 20.8ZM20.8 25.4V25.6Q19.6 25.6 17.1 26Q14.5 22.9 14.5 20.8Q14.5 19.5 15.1 18.8Q15.6 18 16.6 18Q18.4 18 19.6 20.4Q20.8 22.7 20.8 25.4ZM27.9 26Q25.4 25.6 24.2 25.6V25.4Q24.2 22.8 25.4 20.4Q26.6 18 28.4 18Q29.4 18 29.9 18.8Q30.5 19.5 30.5 20.8Q30.5 21.8 29.8 23.1Q29.1 24.5 27.9 26ZM22.5 19.9Q22.4 19.4 22.3 19Q22.2 18.6 22 18.3V15.8Q22 15.5 22.1 15.2Q22.2 14.9 22.5 14.9Q22.9 14.9 22.9 15.8V18.3Q22.8 18.6 22.7 19Q22.6 19.4 22.5 19.9Z",
};

// The four board themes of BoardView: light square, dark square.
static const char* kThemes[4][2] = {
    {"#EEEED2", "#769656"}, {"#F0D9B5", "#B58863"}, {"#EAE9D2", "#4B7399"}, {"#BBBBBB", "#555555"}};

static std::string env(const char* name, const char* fallback) {
    const char* v = std::getenv(name);
    return v && *v ? v : fallback;
}

constexpr int kPuzzles = 30, kEach = 5, kMatchAt = kPuzzles * kEach;  // 10 minutes of puzzles
constexpr double kAlarm = 5, kEnd = 10, kSlide = .4;
static double L = kMatchAt;  // length of the whole loop

static std::string num(double v) {
    char b[32];
    std::snprintf(b, sizeof b, "%.7g", v);
    return b;
}
static std::string loop() { return "' dur='" + num(L) + "s' repeatCount='indefinite'/>"; }

// Shows the enclosing element only from second a to second b of the loop.
static std::string on(double a, double b) {
    std::string values, times;
    if (a > 0) { values = "none;"; times = "0;"; }
    values += "inline";
    times += num(a / L);
    if (b < L) { values += ";none"; times += ";" + num(b / L); }
    return "<animate attributeName='display' calcMode='discrete' values='" + values + "' keyTimes='" + times + loop();
}
static std::string group(double a, double b, const std::string& inner) {
    return std::string(a > 0 ? "<g display='none'>" : "<g>") + on(a, b) + inner + "</g>\n";
}
static std::string text(int x, int y, const char* cls, const std::string& value) {
    return "<text x='" + std::to_string(x) + "' y='" + std::to_string(y) + "' class='" + cls + "'>" + value + "</text>";
}

// A card's content during each [a, b) window: in from the right, out to the left.
static std::string slide(const std::vector<std::pair<double, double>>& windows, const std::string& inner) {
    std::string v = "230 0;", t = "0;", shown = "none;", when = "0;";
    for (auto [a, b] : windows) {
        b = std::min(b, L - kSlide);
        if (a > 0) { v += "230 0;"; t += num(a / L) + ";"; shown += "inline;"; when += num(a / L) + ";"; }
        else { shown = "inline;"; }
        v += "0 0;0 0;-230 0;";
        t += num((a + kSlide) / L) + ";" + num(b / L) + ";" + num((b + kSlide) / L) + ";";
        shown += "none;";
        when += num((b + kSlide) / L) + ";";
    }
    v += "-230 0";
    t += "1";
    shown.pop_back();
    when.pop_back();
    return std::string(windows[0].first > 0 ? "<g display='none'>" : "<g>") +
           "<animate attributeName='display' calcMode='discrete' values='" + shown + "' keyTimes='" + when + loop() +
           "<animateTransform attributeName='transform' type='translate' values='" + v + "' keyTimes='" + t + loop() +
           inner + "</g>\n";
}

static std::string square(Square sq, const char* fill) {
    return "<rect x='" + std::to_string(fileOf(sq) * 45) + "' y='" + std::to_string((7 - rankOf(sq)) * 45) +
           "' width='45' height='45' fill='" + fill + "'/>";
}

struct Step { double at; Board board; Move move; };  // the first step has no move

// The pieces and highlights of a run of positions, until second `end`.
static std::string positions(const std::vector<Step>& steps, double end) {
    const double start = steps[0].at;
    std::string marks, pieces;
    for (size_t i = 0; i < steps.size(); ++i) {
        const Step& s = steps[i];
        double until = i + 1 < steps.size() ? steps[i + 1].at : end;
        std::string m;
        if (i) m += square(s.move.from, "#CDDC39' fill-opacity='.4") + square(s.move.to, "#CDDC39' fill-opacity='.4");
        if (s.board.isInCheck(s.board.sideToMove()))
            m += square(s.board.kingSquare(s.board.sideToMove()), "#E53935' fill-opacity='.67");
        if (!m.empty()) marks += group(s.at, until, m);
    }
    for (Square sq = 0; sq < 64; ++sq) {
        size_t from = 0;  // the step at which the piece now on sq arrived
        for (size_t i = 1; i <= steps.size(); ++i) {
            const Piece p = steps[from].board.pieceAt(sq);
            if (i < steps.size()) {
                const Piece q = steps[i].board.pieceAt(sq);
                if (p.type == q.type && p.color == q.color) continue;
            }
            if (!p.isEmpty()) {
                double a = steps[from].at, b = i < steps.size() ? steps[i].at : end;
                if (i < steps.size() && steps[i].move.to == sq) b += .3;  // captured: wait for the slide
                Square came = sq;
                if (from) {
                    const Move& m = steps[from].move;
                    int rank = rankOf(m.to) * 8;
                    if (sq == m.to) came = m.from;
                    else if (p.type == PieceType::ROOK && m.isCastleKingside && sq == rank + 5) came = rank + 7;
                    else if (p.type == PieceType::ROOK && m.isCastleQueenside && sq == rank + 3) came = rank;
                }
                bool white = p.color == Color::WHITE;
                std::string u = "<use href='#p" + std::to_string(static_cast<int>(p.type)) + "' x='" +
                    std::to_string(fileOf(sq) * 45) + "' y='" + std::to_string((7 - rankOf(sq)) * 45) +
                    "' class='" + (white ? "w" : "b") + "'";
                bool whole = a <= start && b >= end;
                if (whole) u += "/>";
                else {
                    if (a > start) u += " display='none'";
                    u += ">" + on(a, std::min(b, L));
                    if (came != sq) {
                        std::string d = std::to_string((fileOf(came) - fileOf(sq)) * 45) + " " +
                                        std::to_string((rankOf(sq) - rankOf(came)) * 45);
                        u += "<animateTransform attributeName='transform' type='translate' values='" + d + ";" + d +
                             ";0 0;0 0' keyTimes='0;" + num(a / L) + ";" + num((a + .3) / L) + ";1" + loop();
                    }
                    u += "</use>";
                }
                pieces += u + "\n";
            }
            from = i;
        }
    }
    return group(start, end, marks + pieces);
}

static bool apply(Board& board, const std::string& uci, Move& out, std::string* san = nullptr) {
    auto legal = board.generateLegalMoves();
    annotateCheckFlags(board, legal);
    for (const Move& m : legal) {
        if (moveToUci(m) != uci) continue;
        if (san) *san = moveToSAN(board, m, legal);
        UndoInfo undo;
        board.makeMove(m, undo);
        out = m;
        return true;
    }
    return false;
}

// The bar replays after a random pause: it flashes each colour, then fills again,
// and the file counts show under it only while it moves.
constexpr double kBarEvery = 10, kBarJitter = 2.5;          // seconds between replays: 10 +/- 2.5
constexpr double kFlash = 1.0, kFill = 1.2, kFade = .2;     // seconds of each part

struct Key { double at; std::string value; };  // `at` is seconds after a replay starts; -1 is its end

// One <animate> that repeats `keys` for every replay in `lengths`.
static std::string replay(const char* attribute, const std::vector<double>& lengths, const std::vector<Key>& keys,
                          bool discrete = false) {
    double total = 0, start = 0;
    for (double length : lengths) total += length;
    std::string values, times;
    for (double length : lengths) {
        for (const Key& k : keys) {
            values += k.value + ";";
            times += num((start + (k.at < 0 ? length : k.at)) / total) + ";";
        }
        start += length;
    }
    values.pop_back();
    times.pop_back();
    return std::string("<animate attributeName='") + attribute + (discrete ? "' calcMode='discrete" : "") +
           "' values='" + values + "' keyTimes='" + times + "' dur='" + num(total) + "s' repeatCount='indefinite'/>";
}

static std::string languages() {
    double bytes[3] = {std::atof(env("CPP_BYTES", "906").c_str()), std::atof(env("JAVA_BYTES", "84").c_str()),
                       std::atof(env("OTHER_BYTES", "10").c_str())};
    double total = bytes[0] + bytes[1] + bytes[2];
    if (total <= 0) total = bytes[0] = 1;
    const char* colour[3] = {"#F34B7D", "#B07219", "#EDEDED"};

    std::mt19937_64 rng{std::random_device{}()};
    std::uniform_real_distribution<double> jitter(-kBarJitter, kBarJitter);
    std::vector<double> lengths(360);  // about an hour before any repeat
    for (double& length : lengths) length = kBarEvery + jitter(rng);

    auto rect = [](double x, double width, const char* fill, const std::string& inner) {
        return "<rect x='" + num(x) + "' y='32' width='" + num(width) + "' height='10' fill='" + fill + "'>" +
               inner + "</rect>";
    };
    // The colours grow together as one bar: each one pushes those after it.
    std::string out = text(485, 22, "l", "Languages") + rect(382, 206, "#30363D", "");
    double x = 382;
    for (int i = 0; i < 3; ++i) {
        const double width = 206 * bytes[i] / total;
        out += rect(x, width, colour[i],
                    replay("x", lengths, {{0, "382"}, {kFlash, "382"}, {kFlash + kFill, num(x)}, {-1, num(x)}}) +
                    replay("width", lengths, {{0, "0"}, {kFlash, "0"}, {kFlash + kFill, num(width)}, {-1, num(width)}}));
        x += width;
    }
    // First the whole bar flashes each colour in turn.
    out += rect(382, 206, colour[0],
                replay("fill", lengths, {{0, colour[0]}, {kFlash / 3, colour[1]}, {kFlash * 2 / 3, colour[2]}}, true) +
                replay("opacity", lengths, {{0, "1"}, {kFlash, "0"}}, true));

    char shares[200], files[200];
    std::snprintf(shares, sizeof shares,
                  "<tspan fill='#F34B7D'>C++ %.1f%%</tspan>  <tspan fill='#D8902F'>Java %.1f%%</tspan>  "
                  "<tspan fill='#EDEDED'>Other %.1f%%</tspan>",
                  bytes[0] / total * 100, bytes[1] / total * 100, bytes[2] / total * 100);
    std::snprintf(files, sizeof files,
                  "<tspan fill='#8B949E'>Files:</tspan>  <tspan fill='#F34B7D'>%d</tspan>  "
                  "<tspan fill='#D8902F'>%d</tspan>  <tspan fill='#EDEDED'>%d</tspan>",
                  std::atoi(env("CPP_FILES", "0").c_str()), std::atoi(env("JAVA_FILES", "0").c_str()),
                  std::atoi(env("OTHER_FILES", "0").c_str()));
    const double done = kFlash + kFill;
    auto line = [&lengths](const char* value, const char* start, const std::vector<Key>& keys) {
        return std::string("<text x='485' y='57' class='s' xml:space='preserve' opacity='") + start + "'>" +
               replay("opacity", lengths, keys) + value + "</text>";
    };
    return out +
           line(shares, "1", {{0, "1"}, {kFade, "0"}, {done + kFade, "0"}, {done + 2 * kFade, "1"}, {-1, "1"}}) +
           line(files, "0", {{0, "0"}, {kFade, "0"}, {2 * kFade, "1"}, {done, "1"}, {done + kFade, "0"}, {-1, "0"}});
}

// The owner's picture in a circle, from a file holding it as base64.
static std::string avatar() {
    std::ifstream in(env("AVATAR", "avatar.b64"));
    std::string data;
    for (std::string part; in >> part;) data += part;
    const char* type = data.rfind("/9j/", 0) == 0 ? "jpeg" : data.rfind("iVBOR", 0) == 0 ? "png" : nullptr;
    if (!type) return "";
    return std::string("<clipPath id='me'><circle cx='402' cy='32' r='23'/></clipPath>"
                       "<image x='379' y='9' width='46' height='46' clip-path='url(#me)' href='data:image/") +
           type + ";base64," + data + "'/>";
}

// The icon file as an image on a white disc, or nothing if there is no file.
static std::string icon(std::string name) {
    for (char& ch : name) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    for (const char* ext : {"png", "svg"}) {
        std::ifstream in("terminal/tools/icons/" + name + "." + ext, std::ios::binary);
        if (!in) continue;
        const std::string data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        const char* abc = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        std::string b64;
        unsigned buffer = 0;
        int bits = 0;
        for (unsigned char ch : data) {
            buffer = (buffer << 8) | ch;
            for (bits += 8; bits >= 6; bits -= 6) b64 += abc[(buffer >> (bits - 6)) & 63];
        }
        if (bits) b64 += abc[(buffer << (6 - bits)) & 63];
        while (b64.size() % 4) b64 += '=';
        return "<circle cx='394' cy='43' r='12' fill='#FFF'/><image x='385' y='34' width='18' height='18' href='data:image/" +
               std::string(ext[0] == 's' ? "svg+xml" : "png") + ";base64," + b64 + "'/>";
    }
    return "";
}

// The contact card: a new platform every 3 seconds, sliding up from below.
static std::string contacts() {
    struct Contact { const char *name, *badge, *colour, *handle; };
    // Icons come from terminal/tools/icons/<name in lower case>.png or .svg.
    static const Contact list[] = {
        {"Gmail", "Gm", "#C0392B", "0ax82l@gmail.com"}, {"Outlook", "Ol", "#2471A3", "ax82l@outlook.com"},
        {"Facebook", "Fb", "#34569B", "Mouain Zerdoum"},              {"Instagram", "Ig", "#A23B82", "@ax82l"},
        {"TikTok", "Tk", "#3A3F47", "@ax82l"},                {"WhatsApp", "Wa", "#1E8449", "@ax82l"},
        {"Telegram", "Tg", "#2E86C1", "@ax82l"}};
    const int count = sizeof list / sizeof *list, each = 3, cycle = count * each;
    std::string out = text(485, 18, "l", "Contact") +
        "<clipPath id='contact'><rect x='370' y='24' width='230' height='40'/></clipPath><g clip-path='url(#contact)'>";
    for (int i = 0; i < count; ++i) {
        const Contact& c = list[i];
        const bool bare = !*c.handle;
        out += "<g transform='translate(0 44)'><animateTransform attributeName='transform' type='translate' "
               "values='0 44;0 0;0 0;0 -44;0 -44' keyTimes='0;" + num(.4 / cycle) + ";" + num(1.0 * each / cycle) +
               ";" + num((each + .4) / cycle) + ";1' begin='-" + std::to_string((count - i) % count * each) +
               "s' dur='" + std::to_string(cycle) + "s' repeatCount='indefinite'/>" +
               (icon(c.name).empty()
                   ? "<circle cx='394' cy='43' r='12' fill='" + std::string(c.colour) + "'/>" + text(394, 47, "s", c.badge)
                   : icon(c.name)) +
               text(485, bare ? 47 : 39, "s", c.name) + (bare ? "" : text(485, 54, "s", c.handle)) + "</g>";
    }
    return out + "</g>";
}

struct Ply { std::string uci, san; long white = 0, black = 0, nps = 0; int depth = 0, score = 0; Board board; Move move; };
struct Match {
    std::string fen, result;
    int custom = 0, base = 0, inc = 0, fifty = 1, repetition = 1, castling = 1, engine[2][3] = {};
    Board start;
    std::vector<Ply> plies;
};

static bool readMatch(const char* path, Match& g) {
    std::ifstream in(path);
    Board board;
    for (std::string line; std::getline(in, line);) {
        std::istringstream s(line);
        std::string key;
        s >> key;
        if (key == "fen") { std::getline(s >> std::ws, g.fen); if (!g.start.loadFEN(g.fen)) return false; board.loadFEN(g.fen); }
        else if (key == "custom") s >> g.custom;
        else if (key == "tc") s >> g.base >> g.inc;
        else if (key == "rules") s >> g.fifty >> g.repetition >> g.castling;
        else if (key == "white") s >> g.engine[0][0] >> g.engine[0][1] >> g.engine[0][2];
        else if (key == "black") s >> g.engine[1][0] >> g.engine[1][1] >> g.engine[1][2];
        else if (key == "result") std::getline(s >> std::ws, g.result);
        else if (key == "m") {
            Ply p;
            s >> p.uci >> p.white >> p.black >> p.depth >> p.score >> p.nps;
            if (!apply(board, p.uci, p.move, &p.san)) return false;
            p.board = board;
            g.plies.push_back(p);
        }
    }
    return !g.result.empty() && !g.plies.empty();
}

static std::string clockText(long ms) {
    char b[32];
    std::snprintf(b, sizeof b, "%ld:%04.1f", ms / 60000, (ms % 60000) / 1000.0);
    return b;
}

// Numbered move pairs, as in a PGN.
static std::vector<std::string> pgnLines(const Match& g, size_t count) {
    std::vector<std::string> out;
    int number = g.start.fullmoveNumber();
    bool white = g.start.sideToMove() == Color::WHITE;
    for (size_t i = 0; i < count; ++i) {
        if (white) out.push_back(std::to_string(number) + ". " + g.plies[i].san);
        else {
            if (out.empty()) out.push_back(std::to_string(number) + "... " + g.plies[i].san);
            else out.back() += "  " + g.plies[i].san;
            ++number;
        }
        white = !white;
    }
    return out;
}

int main(int argc, char** argv) {
    std::mt19937_64 rng{std::random_device{}()};
    Match g;
    const bool match = argc > 1 && readMatch(argv[1], g);
    const double go = kMatchAt + kAlarm;
    const double over = match ? go + static_cast<double>(g.plies.size()) + 1 : kMatchAt;
    L = match ? over + kEnd : kMatchAt;

    // Two themes per loop; the second one stays through the match.
    int previous = std::atoi(env("PREVIOUS_THEME", "-1").c_str());
    auto pick = [&rng](int avoid) {
        int t;
        do t = static_cast<int>(rng() % 4); while (t == avoid);
        return t;
    };
    int first = pick(previous), second = pick(first);

    auto& o = std::cout;
    o << "<svg xmlns='http://www.w3.org/2000/svg' viewBox='-1 -1 602 362' width='602' height='362'>\n"
      << "<!--theme:" << second << "-->\n<style>text{font-family:Roboto,Arial,sans-serif;text-anchor:middle}"
      << ".c{font-size:8px;fill:#000;fill-opacity:.67}.l{font-size:12px;fill:#8B949E}"
      << ".v{font-size:18px;font-weight:bold;fill:#E6EDF3}.s{font-size:10px;fill:#E6EDF3}"
      << "use{stroke-width:1.6;stroke-opacity:.35;paint-order:stroke;stroke-linejoin:round}"
      << ".w{fill:#F5F5F5;stroke:#000}.b{fill:#141414;stroke:#FFF}</style>\n<defs>";
    for (int t = 0; t < 6; ++t) o << "<path id='p" << t + 1 << "' d='" << kPieces[t] << "'/>\n";
    for (int i = 0; i < 5; ++i)
        o << "<clipPath id='c" << i << "'><rect x='370' y='" << i * 74 << "' width='230' height='64'/></clipPath>";
    o << "</defs>\n";

    for (int layer = 0; layer < 2; ++layer) {
        std::string squares;
        for (Square sq = 0; sq < 64; ++sq)
            squares += square(sq, kThemes[layer ? second : first][(fileOf(sq) + rankOf(sq)) % 2 ? 0 : 1]);
        o << (layer ? group(kMatchAt / 2.0, L, squares) : squares);
    }
    for (int i = 0; i < 8; ++i)
        o << "<text class='c' x='5.4' y='" << (7 - i) * 45 + 10 << "'>" << i + 1 << "</text>"
          << "<text class='c' x='" << i * 45 + 39.6 << "' y='357.8'>" << char('a' + i) << "</text>\n";

    // Puzzles: the position, then the mating move a second later.
    int done = 0;
    for (int attempt = 0; attempt < kPuzzles * 100 && done < kPuzzles; ++attempt) {
        auto showcase = puzzle::makeMateShowcase(rng);
        Board board;
        if (!showcase || !board.loadFEN(showcase->fenBefore)) continue;
        std::vector<Step> steps{{done * 1.0 * kEach, board, {}}};
        Move m;
        if (!apply(board, showcase->mateMoveUci, m)) continue;
        steps.push_back({steps[0].at + 1, board, m});
        ++done;
        // The last puzzle stays frozen while the alarm flashes.
        o << positions(steps, done * kEach + (done == kPuzzles && match ? kAlarm : 0));
    }
    if (done < kPuzzles) { std::cerr << "only " << done << " positions\n"; return 1; }

    if (match) {
        std::vector<Step> steps{{go, g.start, {}}};
        for (size_t i = 0; i < g.plies.size(); ++i) steps.push_back({go + 1 + i, g.plies[i].board, g.plies[i].move});
        o << positions(steps, L);
        for (int i = 0; i < 5; ++i)  // five red flashes
            o << group(kMatchAt + i, kMatchAt + i + .5, "<rect width='360' height='360' fill='#E53935' fill-opacity='.55'/>");
    }

    // The five cards.
    const std::string project[5] = {
        avatar() + text(505, 22, "l", "Project") + text(505, 48, "v", "Chess by ax82l"),
        text(485, 22, "l", "License") + text(485, 48, "v", "GPL-3.0"),
        text(485, 22, "l", "Commits") + text(485, 48, "v", env("COMMITS", "-")),
        languages(),
        contacts()};
    std::string cards[5];
    // Turns content drawn for the top card into card i, clipped to it.
    auto place = [](int i, const std::string& inner) {
        return "<g transform='translate(0 " + std::to_string(i * 74) + ")'>" + inner + "</g>";
    };

    if (!match) for (int i = 0; i < 5; ++i) cards[i] = project[i];
    else {
        const std::string tc = std::to_string(g.base) + "s + 0." + std::to_string(g.inc) + "s";
        std::string where = text(485, 44, "s", "Starting Position");
        if (g.custom) {
            size_t cut = g.fen.find(' ');
            where = text(485, 40, "c2", g.fen.substr(0, cut)) + text(485, 54, "c2", g.fen.substr(cut + 1));
        }
        auto info = [&g](int side) {
            return text(485, 18, "l", side ? "Black Engine" : "White Engine") +
                   text(485, 36, "s", "Stockfish") +
                   text(485, 52, "s", "Skill " + std::to_string(g.engine[side][0]) + " · Hash " +
                        std::to_string(g.engine[side][1]) + " MB · Threads " + std::to_string(g.engine[side][2]));
        };
        const std::string before[5] = {
            text(485, 28, "s", "A real engine match") + text(485, 48, "v", "Starting soon"),
            text(485, 20, "l", "Time control " + tc) + where,
            text(485, 18, "l", "Game rules") +
                text(485, 34, "s", std::string("50-move rule: ") + (g.fifty ? "on" : "off")) +
                text(485, 46, "s", std::string("Threefold repetition: ") + (g.repetition ? "on" : "off")) +
                text(485, 58, "s", std::string("Castling: ") + (g.castling ? "allowed" : "not allowed")),
            info(0), info(1)};

        // Live content: one group for every moment of the game.
        std::string live[5] = {text(485, 38, "v", "Engine Match"), "", "", "", ""};
        for (size_t i = 0; i <= g.plies.size(); ++i) {
            double a = i ? go + i : go, b = i < g.plies.size() ? go + i + 1 : over;
            const Board& board = i ? g.plies[i - 1].board : g.start;
            long w = i ? g.plies[i - 1].white : g.base * 1000L, k = i ? g.plies[i - 1].black : g.base * 1000L;
            live[1] += group(a, b, text(485, 20, "l", board.sideToMove() == Color::WHITE ? "White to move" : "Black to move") +
                                   text(485, 46, "v", clockText(w) + "  |  " + clockText(k)));
            auto lines = pgnLines(g, i);
            std::string last = text(485, 16, "l", "Moves");
            for (size_t n = lines.size() > 3 ? lines.size() - 3 : 0, row = 0; n < lines.size(); ++n, ++row)
                last += text(485, 31 + static_cast<int>(row) * 13, "s", lines[n]);
            live[2] += group(a, b, last);
            for (int side = 0; side < 2; ++side) {
                const Ply* p = nullptr;  // this engine's latest search
                for (size_t n = i; n-- > 0;)
                    if ((g.plies[n].board.sideToMove() == Color::BLACK) == (side == 0)) { p = &g.plies[n]; break; }
                std::string body = text(485, 18, "l", side ? "Black Engine Info" : "White Engine Info");
                if (p) {
                    char eval[32];
                    if (std::abs(p->score) >= 100000) std::snprintf(eval, sizeof eval, "mate");
                    else std::snprintf(eval, sizeof eval, "%+.2f", p->score / 100.0);
                    body += text(485, 36, "s", "Depth " + std::to_string(p->depth) + " · Eval " + eval) +
                            text(485, 52, "s", std::to_string(p->nps / 1000) + "k positions/s");
                } else body += text(485, 40, "s", "Waiting");
                live[3 + side] += group(a, b, body);
            }
        }

        // The result, with the whole PGN rising like film credits.
        auto lines = pgnLines(g, g.plies.size());
        std::string credits;
        for (size_t n = 0; n < lines.size(); ++n) credits += text(485, 12 + static_cast<int>(n) * 13, "s", lines[n]);
        const std::string rise = "<g><animateTransform attributeName='transform' type='translate' values='0 64;0 64;0 -" +
            std::to_string(lines.size() * 13 + 4) + ";0 -" + std::to_string(lines.size() * 13 + 4) +
            "' keyTimes='0;" + num(over / L) + ";" + num((L - kSlide) / L) + ";1" + loop() + credits + "</g>";
        const std::string after[5] = {
            text(485, 26, "v", "Match ended") + text(485, 49, "s", g.result),
            text(485, 20, "l", "Final clocks") +
                text(485, 46, "v", clockText(g.plies.back().white) + "  |  " + clockText(g.plies.back().black)),
            rise, "", ""};

        std::vector<std::pair<double, double>> mine, theirs{{0.0, static_cast<double>(kMatchAt)}};
        bool turn = true;  // match information and project information take turns
        for (double a = go; a < over; a += 5, turn = !turn)
            (turn ? mine : theirs).push_back({a, std::min(a + 5, over)});
        for (int i = 0; i < 5; ++i)
            cards[i] = slide(theirs, project[i]) + slide({{kMatchAt, go}}, before[i]) + slide(mine, live[i]) +
                       slide({{over, L}}, after[i]);
    }
    o << "<style>.c2{font-size:8px;fill:#E6EDF3}</style>\n";
    for (int i = 0; i < 5; ++i) {
        o << "<rect x='370' y='" << i * 74 << "' width='230' height='64' rx='6' fill='#161B22' stroke='#30363D'/>\n"
          << "<g clip-path='url(#c" << i << ")'>" << place(i, cards[i]) << "</g>\n";
    }
    if (match)
        for (int i = 0; i < 5; ++i)
            o << group(kMatchAt + i, kMatchAt + i + .5,
                       "<rect x='370' y='0' width='230' height='64' rx='6' fill='none' stroke='#E53935' stroke-width='3'/>");
    o << "</svg>\n";
    return 0;
}
