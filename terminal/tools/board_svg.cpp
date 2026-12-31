// board_svg.cpp - writes 120 random mates, after the mating move, as an animated SVG.
// Copyright (C) 2026 ax82l. License: GPL-3.0-or-later.
#include "board.hpp"
#include "move_utils.hpp"
#include "puzzle_showcase.hpp"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <iostream>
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

static void card(int row, const std::string& label, const std::string& value) {
    int y = row * 74;
    std::cout << "<rect x='370' y='" << y << "' width='230' height='64' rx='6' fill='#161B22' stroke='#30363D'/>"
              << "<text x='485' y='" << y + 22 << "' class='l'>" << label << "</text>";
    if (!value.empty()) std::cout << "<text x='485' y='" << y + 48 << "' class='v'>" << value << "</text>";
    std::cout << "\n";
}

// C++, Java and the rest share one bar, jostle for room, then settle on the real shares.
static void languages(int row) {
    double cpp = std::atof(env("CPP_BYTES", "906").c_str()), java = std::atof(env("JAVA_BYTES", "84").c_str()),
           other = std::atof(env("OTHER_BYTES", "10").c_str());
    double total = cpp + java + other;
    if (total <= 0) total = cpp = 1;
    const double share[3] = {cpp / total, java / total, other / total};
    const double fight[6][3] = {{share[0], share[1], share[2]}, {.20, .65, .15}, {.55, .10, .35},
                                {.30, .45, .25}, {share[0], share[1], share[2]}, {share[0], share[1], share[2]}};
    const char* colour[3] = {"#F34B7D", "#B07219", "#EDEDED"};
    card(row, "Languages", "");
    int y = row * 74;
    for (int part = 0; part < 3; ++part) {
        std::string xs, ws;
        for (int step = 0; step < 6; ++step) {
            double left = 0;
            for (int i = 0; i < part; ++i) left += fight[step][i];
            xs += std::to_string(382 + 206 * left) + ";";
            ws += std::to_string(206 * fight[step][part]) + ";";
        }
        xs.pop_back();
        ws.pop_back();
        const char* timing = "' keyTimes='0;.06;.12;.18;.25;1' dur='12s' repeatCount='indefinite'/>";
        std::cout << "<rect x='" << 382 + 206 * (part == 0 ? 0 : part == 1 ? share[0] : share[0] + share[1])
                  << "' y='" << y + 32 << "' width='" << 206 * share[part] << "' height='10' fill='" << colour[part] << "'>"
                  << "<animate attributeName='x' values='" << xs << timing
                  << "<animate attributeName='width' values='" << ws << timing << "</rect>\n";
    }
    char line[200];
    std::snprintf(line, sizeof line,
                  "<tspan fill='#F34B7D'>C++ %.1f%%</tspan>  <tspan fill='#D8902F'>Java %.1f%%</tspan>  "
                  "<tspan fill='#EDEDED'>Other %.1f%%</tspan>",
                  share[0] * 100, share[1] * 100, share[2] * 100);
    std::cout << "<text x='485' y='" << y + 57 << "' class='s' xml:space='preserve'>" << line << "</text>\n";
}

int main() {
    constexpr int kFrames = 120, kSeconds = 5, kLoop = kFrames * kSeconds;
    std::mt19937_64 rng{std::random_device{}()};
    auto& o = std::cout;

    // Two themes per loop, five minutes each, never the same one twice in a row.
    int previous = std::atoi(env("PREVIOUS_THEME", "-1").c_str());
    auto pick = [&rng](int avoid) {
        int t;
        do t = static_cast<int>(rng() % 4); while (t == avoid);
        return t;
    };
    int first = pick(previous), second = pick(first);

    o << "<svg xmlns='http://www.w3.org/2000/svg' viewBox='-1 -1 602 362' width='602' height='362'>\n"
      << "<!--theme:" << second << "-->\n<style>"
      << ".f{visibility:hidden;animation:s " << kLoop << "s step-end infinite}"
      << "@keyframes s{0%{visibility:visible}" << 100.0 / kFrames << "%,100%{visibility:hidden}}"
      << ".n{visibility:hidden;animation:n " << kLoop << "s step-end infinite}"
      << "@keyframes n{50%{visibility:visible}}"
      << "text{font-family:Roboto,Arial,sans-serif;text-anchor:middle}"
      << ".c{font-size:8px;fill:#000;fill-opacity:.67}.l{font-size:12px;fill:#8B949E}"
      << ".v{font-size:18px;font-weight:bold;fill:#E6EDF3}.s{font-size:10px}</style>\n<defs>";
    for (int t = 0; t < 6; ++t) o << "<path id='p" << t + 1 << "' d='" << kPieces[t] << "'/>\n";
    o << "</defs>\n";

    for (int layer = 0; layer < 2; ++layer) {
        const int theme = layer ? second : first;
        o << (layer ? "<g class='n'>" : "<g>");
        for (Square sq = 0; sq < 64; ++sq)
            o << "<rect x='" << fileOf(sq) * 45 << "' y='" << (7 - rankOf(sq)) * 45
              << "' width='45' height='45' fill='" << kThemes[theme][(fileOf(sq) + rankOf(sq)) % 2 ? 0 : 1] << "'/>";
        o << "</g>\n";
    }
    for (int i = 0; i < 8; ++i)
        o << "<text class='c' x='5.4' y='" << (7 - i) * 45 + 10 << "'>" << i + 1 << "</text>"
          << "<text class='c' x='" << i * 45 + 39.6 << "' y='357.8'>" << char('a' + i) << "</text>\n";

    card(0, "Project", "Chess by ax82l");
    card(1, "License", "GPL-3.0");
    card(2, "Commits", env("COMMITS", "-"));
    languages(3);
    card(4, "Contact", "0ax82l@gmail.com");

    int done = 0;
    for (int attempt = 0; attempt < kFrames * 100 && done < kFrames; ++attempt) {
        auto showcase = puzzle::makeMateShowcase(rng);
        Board board;
        if (!showcase || !board.loadFEN(showcase->fenBefore)) continue;
        for (const Move& m : board.generateLegalMoves()) {
            if (moveToUci(m) != showcase->mateMoveUci) continue;
            UndoInfo undo;
            board.makeMove(m, undo);
            Square king = board.kingSquare(board.sideToMove());

            // The first frame stays visible where animations are not supported.
            o << "<g class='f' style='animation-delay:" << done * kSeconds << "s'>\n";
            for (Square sq = 0; sq < 64; ++sq) {
                int x = fileOf(sq) * 45, y = (7 - rankOf(sq)) * 45;
                // Translucent, like the app, so one highlight suits every theme.
                const char* mark = nullptr;
                if (sq == m.from || sq == m.to) mark = "#CDDC39' fill-opacity='.4";
                if (sq == king) mark = "#E53935' fill-opacity='.67";
                if (mark) o << "<rect x='" << x << "' y='" << y << "' width='45' height='45' fill='" << mark << "'/>";
                Piece p = board.pieceAt(sq);
                if (p.isEmpty()) continue;
                bool white = p.color == Color::WHITE;
                o << "<use href='#p" << static_cast<int>(p.type) << "' x='" << x << "' y='" << y
                  << "' fill='" << (white ? "#F5F5F5" : "#141414") << "' stroke='" << (white ? "#000000" : "#FFFFFF")
                  << "' stroke-width='1.6' stroke-opacity='.35' paint-order='stroke' stroke-linejoin='round'/>\n";
            }
            o << "</g>\n";
            ++done;
            break;
        }
    }
    o << "</svg>\n";
    if (done < kFrames) { std::cerr << "only " << done << " positions\n"; return 1; }
    return 0;
}
