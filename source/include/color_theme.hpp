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
// Every color the UI ever draws (last-move highlight, check highlight,
// legal-move dots) is DERIVED mathematically from the two theme colors
// (light square / dark square) rather than hardcoded. This guarantees that
// no matter what the user sets /theme to, highlights stay visibly distinct
// from the board and from each other.
#pragma once
#include <string>
#include <optional>

namespace chess::ui {

struct RGB {
    int r = 0, g = 0, b = 0;
};

struct HSL {
    double h = 0; // 0-360
    double s = 0; // 0-1
    double l = 0; // 0-1
};

// --- Conversions ---
RGB hexToRgb(const std::string& hex);          // accepts "#RRGGBB" or "RRGGBB"
std::string rgbToHex(const RGB& c);
HSL rgbToHsl(const RGB& c);
RGB hslToRgb(const HSL& hsl);

// Validates a string looks like a hex color (3 or 6 hex digits, optional '#').
bool isValidHex(const std::string& hex);

// --- ANSI escape helpers ---
std::string ansiBg(const RGB& c);   // background color escape
std::string ansiFg(const RGB& c);   // foreground (text/piece) color escape

// --- Derived color math ---

// Shifts a square's own color toward a "selection" hue and boosts saturation
// slightly, used for the last-move highlight. Because it's derived from the
// square's own color, it always stays visibly different from it while still
// belonging to the same theme.
RGB deriveHighlight(const RGB& squareColor);

// Escape-from-red algorithm for the check highlight:
// the closer the user's chosen color sits to pure red (by hue distance),
// the harder the result gets pulled toward pure red; colors already far
// from red are left closer to the user's original pick.
RGB deriveCheckColor(const RGB& userPreference);

// Legal-move dot color: the midpoint between the two derived highlight
// colors (light-square highlight and dark-square highlight).
RGB deriveLegalMoveDot(const RGB& highlightLight, const RGB& highlightDark);

// WCAG-style relative luminance contrast ratio between two colors (1.0 = no
// contrast, 21.0 = max possible contrast, black on white).
double contrastRatio(const RGB& a, const RGB& b);

// If `color` doesn't contrast enough against `background`, nudges its
// lightness (in HSL space) until it does, up to a safe number of steps.
// Guarantees highlights never silently blend into the board.
RGB ensureContrast(const RGB& color, const RGB& background, double minRatio = 1.6);

// A full theme: the two board square colors, plus everything else derived
// from them (and from the user's check-color preference, if any).
struct Theme {
    RGB lightSquare{235, 236, 208};   // default: soft cream (Lichess-like)
    RGB darkSquare{119, 149, 86};     // default: soft green
    RGB checkPreference{255, 0, 0};   // default: pure red; user can override via /settings

    RGB lastMoveLight() const { return ensureContrast(deriveHighlight(lightSquare), lightSquare); }
    RGB lastMoveDark()  const { return ensureContrast(deriveHighlight(darkSquare), darkSquare); }

    RGB checkColor() const {
        RGB c = deriveCheckColor(checkPreference);
        // Check must read clearly against whichever square the king sits on,
        // so we guard against both possible backgrounds and take the safer result.
        RGB guardedLight = ensureContrast(c, lightSquare);
        RGB guardedDark  = ensureContrast(c, darkSquare);
        // Prefer the one closer to the original derived color (least distorted).
        auto dist = [](const RGB& a, const RGB& b) {
            return (a.r-b.r)*(a.r-b.r) + (a.g-b.g)*(a.g-b.g) + (a.b-b.b)*(a.b-b.b);
        };
        return dist(guardedLight, c) <= dist(guardedDark, c) ? guardedLight : guardedDark;
    }

    RGB legalMoveDot() const { return deriveLegalMoveDot(lastMoveLight(), lastMoveDark()); }
};

} // namespace chess::ui
