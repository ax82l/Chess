// color_theme.hpp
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
#include <vector>
#include <optional>

namespace chess::ui {

enum class PieceShape { Normal, Letter, Blindfold };

struct RGB {
    int r = 0, g = 0, b = 0;
};

struct HSL {
    double h = 0;
    double s = 0;
    double l = 0;
};

RGB hexToRgb(const std::string& hex);
std::string rgbToHex(const RGB& c);
HSL rgbToHsl(const RGB& c);
RGB hslToRgb(const HSL& hsl);

bool isValidHex(const std::string& hex);

std::string ansiBg(const RGB& c);
std::string ansiFg(const RGB& c);

RGB deriveHighlight(const RGB& squareColor);

RGB deriveCheckColor(const RGB& userPreference);

RGB deriveLegalMoveDot(const RGB& highlightLight, const RGB& highlightDark);

double contrastRatio(const RGB& a, const RGB& b);

RGB ensureContrast(const RGB& color, const RGB& background, double minRatio = 1.6);

RGB ensureContrastAgainstAll(const RGB& color, const std::vector<RGB>& backgrounds, double minRatio = 1.6);

RGB enforcePieceLightnessSide(const RGB& color, bool isWhiteSide, double thresholdL, double margin = 0.04);

RGB cursorColor(const RGB& background);

struct Theme {
    RGB lightSquare{0x2A, 0x30, 0x3E};
    RGB darkSquare{0x81, 0x8A, 0x9B};
    RGB checkPreference{255, 0, 0};

    RGB pieceBoundary{0x7F, 0x7F, 0x7F};
    RGB whitePiecePreference{0xF5, 0xF5, 0xF5};
    RGB blackPiecePreference{0x14, 0x14, 0x14};
    PieceShape pieceShape = PieceShape::Normal;

    bool showCoordinates = true;

    RGB lastMoveLight() const {
        return ensureContrastAgainstAll(deriveHighlight(lightSquare), {lightSquare, whitePieceColor(), blackPieceColor()});
    }
    RGB lastMoveDark() const {
        return ensureContrastAgainstAll(deriveHighlight(darkSquare), {darkSquare, whitePieceColor(), blackPieceColor()});
    }

    RGB checkColor() const {
        RGB c = deriveCheckColor(checkPreference);

        RGB guardedLight = ensureContrastAgainstAll(c, {lightSquare, whitePieceColor(), blackPieceColor()});
        RGB guardedDark  = ensureContrastAgainstAll(c, {darkSquare, whitePieceColor(), blackPieceColor()});

        auto dist = [](const RGB& a, const RGB& b) {
            return (a.r-b.r)*(a.r-b.r) + (a.g-b.g)*(a.g-b.g) + (a.b-b.b)*(a.b-b.b);
        };
        return dist(guardedLight, c) <= dist(guardedDark, c) ? guardedLight : guardedDark;
    }

    RGB hintPreference{255, 195, 0};
    RGB hintColor() const {
        RGB c = deriveCheckColor(hintPreference);
        RGB guardedLight = ensureContrastAgainstAll(c, {lightSquare, whitePieceColor(), blackPieceColor()});
        RGB guardedDark  = ensureContrastAgainstAll(c, {darkSquare, whitePieceColor(), blackPieceColor()});
        auto dist = [](const RGB& a, const RGB& b) {
            return (a.r-b.r)*(a.r-b.r) + (a.g-b.g)*(a.g-b.g) + (a.b-b.b)*(a.b-b.b);
        };
        return dist(guardedLight, c) <= dist(guardedDark, c) ? guardedLight : guardedDark;
    }

    RGB legalMoveDot() const { return deriveLegalMoveDot(lastMoveLight(), lastMoveDark()); }

    RGB whitePieceColor() const {
        double threshold = rgbToHsl(pieceBoundary).l;
        return enforcePieceLightnessSide(whitePiecePreference, true, threshold);
    }
    RGB blackPieceColor() const {
        double threshold = rgbToHsl(pieceBoundary).l;
        return enforcePieceLightnessSide(blackPiecePreference, false, threshold);
    }
};

}
