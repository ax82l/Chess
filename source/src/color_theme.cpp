// color_theme.cpp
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
#include "color_theme.hpp"
#include <algorithm>
#include <cmath>
#include <cctype>
#include <sstream>

namespace chess::ui {

namespace {
    int hexPairToInt(const std::string& s, size_t pos) {
        return std::stoi(s.substr(pos, 2), nullptr, 16);
    }
}

bool isValidHex(const std::string& hex) {
    std::string h = hex;
    if (!h.empty() && h[0] == '#') h = h.substr(1);
    if (h.size() != 3 && h.size() != 6) return false;
    return std::all_of(h.begin(), h.end(), [](unsigned char c) { return isxdigit(c); });
}

RGB hexToRgb(const std::string& hex) {
    std::string h = hex;
    if (!h.empty() && h[0] == '#') h = h.substr(1);
    if (h.size() == 3) {
        // Expand shorthand "abc" -> "aabbcc"
        std::string expanded;
        for (char c : h) { expanded += c; expanded += c; }
        h = expanded;
    }
    if (h.size() != 6) return RGB{0, 0, 0}; // caller should validate with isValidHex first
    RGB c;
    c.r = hexPairToInt(h, 0);
    c.g = hexPairToInt(h, 2);
    c.b = hexPairToInt(h, 4);
    return c;
}

std::string rgbToHex(const RGB& c) {
    std::ostringstream out;
    out << "#";
    auto clampByte = [](int v) { return std::clamp(v, 0, 255); };
    out << std::hex << std::uppercase;
    for (int v : {clampByte(c.r), clampByte(c.g), clampByte(c.b)}) {
        if (v < 16) out << "0";
        out << v;
    }
    return out.str();
}

HSL rgbToHsl(const RGB& c) {
    double r = c.r / 255.0, g = c.g / 255.0, b = c.b / 255.0;
    double maxV = std::max({r, g, b}), minV = std::min({r, g, b});
    double h = 0, s = 0, l = (maxV + minV) / 2.0;
    double delta = maxV - minV;

    if (delta > 1e-9) {
        s = delta / (1.0 - std::abs(2.0 * l - 1.0));
        if (maxV == r)      h = 60.0 * std::fmod(((g - b) / delta), 6.0);
        else if (maxV == g) h = 60.0 * (((b - r) / delta) + 2.0);
        else                h = 60.0 * (((r - g) / delta) + 4.0);
        if (h < 0) h += 360.0;
    }
    return HSL{h, s, l};
}

RGB hslToRgb(const HSL& hsl) {
    double h = hsl.h, s = std::clamp(hsl.s, 0.0, 1.0), l = std::clamp(hsl.l, 0.0, 1.0);
    double c = (1.0 - std::abs(2.0 * l - 1.0)) * s;
    double x = c * (1.0 - std::abs(std::fmod(h / 60.0, 2.0) - 1.0));
    double m = l - c / 2.0;
    double r1, g1, b1;

    if      (h < 60)  { r1 = c; g1 = x; b1 = 0; }
    else if (h < 120) { r1 = x; g1 = c; b1 = 0; }
    else if (h < 180) { r1 = 0; g1 = c; b1 = x; }
    else if (h < 240) { r1 = 0; g1 = x; b1 = c; }
    else if (h < 300) { r1 = x; g1 = 0; b1 = c; }
    else              { r1 = c; g1 = 0; b1 = x; }

    return RGB{
        static_cast<int>(std::round((r1 + m) * 255.0)),
        static_cast<int>(std::round((g1 + m) * 255.0)),
        static_cast<int>(std::round((b1 + m) * 255.0))
    };
}

std::string ansiBg(const RGB& c) {
    return "\033[48;2;" + std::to_string(c.r) + ";" + std::to_string(c.g) + ";" + std::to_string(c.b) + "m";
}

std::string ansiFg(const RGB& c) {
    return "\033[38;2;" + std::to_string(c.r) + ";" + std::to_string(c.g) + ";" + std::to_string(c.b) + "m";
}

RGB deriveHighlight(const RGB& squareColor) {
    HSL hsl = rgbToHsl(squareColor);
    // Shift toward a warm "selection" hue (~55 degrees = yellow-gold, the
    // conventional "this square was involved in the last move" color used
    // by most chess UIs), and boost saturation so it reads clearly even on
    // a near-gray theme.
    constexpr double TARGET_HUE = 55.0;
    constexpr double SHIFT_AMOUNT = 0.65; // how far to pull toward the target hue (0..1)

    double diff = TARGET_HUE - hsl.h;
    // Take the shortest path around the color wheel.
    if (diff > 180.0) diff -= 360.0;
    if (diff < -180.0) diff += 360.0;

    HSL shifted;
    shifted.h = std::fmod(hsl.h + diff * SHIFT_AMOUNT + 360.0, 360.0);
    shifted.s = std::clamp(hsl.s * 0.4 + 0.55, 0.0, 1.0); // push saturation up
    shifted.l = std::clamp(hsl.l, 0.35, 0.75);              // keep lightness in a visible mid-range

    return hslToRgb(shifted);
}

RGB deriveCheckColor(const RGB& userPreference) {
    constexpr RGB PURE_RED{255, 0, 0};
    HSL pref = rgbToHsl(userPreference);
    HSL red = rgbToHsl(PURE_RED); // hue = 0

    // Circular hue distance, 0..180.
    double dist = std::abs(pref.h - red.h);
    if (dist > 180.0) dist = 360.0 - dist;

    // The closer the user's pick already is to red, the harder we pull it
    // toward pure red (they clearly intended "red-ish", so commit fully).
    // The farther it is, the more we respect their original choice.
    double pullToRed = 1.0 - (dist / 180.0);

    HSL result;
    // Interpolate hue along the shortest arc toward 0 (red).
    double hueDiff = red.h - pref.h;
    if (hueDiff > 180.0) hueDiff -= 360.0;
    if (hueDiff < -180.0) hueDiff += 360.0;
    result.h = std::fmod(pref.h + hueDiff * pullToRed + 360.0, 360.0);
    // Saturation/lightness also pulled toward a strong, alarming red.
    result.s = pref.s + (red.s - pref.s) * pullToRed;
    result.l = pref.l + (0.5 - pref.l) * pullToRed; // pure red's HSL lightness is 0.5

    return hslToRgb(result);
}

RGB deriveLegalMoveDot(const RGB& highlightLight, const RGB& highlightDark) {
    HSL a = rgbToHsl(highlightLight);
    HSL b = rgbToHsl(highlightDark);

    double hueDiff = b.h - a.h;
    if (hueDiff > 180.0) hueDiff -= 360.0;
    if (hueDiff < -180.0) hueDiff += 360.0;

    HSL mid;
    mid.h = std::fmod(a.h + hueDiff * 0.5 + 360.0, 360.0);
    mid.s = (a.s + b.s) / 2.0;
    mid.l = (a.l + b.l) / 2.0;
    return hslToRgb(mid);
}

double contrastRatio(const RGB& a, const RGB& b) {
    auto relLuminance = [](const RGB& c) {
        auto channel = [](int v) {
            double c = v / 255.0;
            return (c <= 0.03928) ? (c / 12.92) : std::pow((c + 0.055) / 1.055, 2.4);
        };
        return 0.2126 * channel(c.r) + 0.7152 * channel(c.g) + 0.0722 * channel(c.b);
    };
    double la = relLuminance(a) + 0.05;
    double lb = relLuminance(b) + 0.05;
    return (la > lb) ? (la / lb) : (lb / la);
}

RGB enforcePieceLightnessSide(const RGB& color, bool isWhiteSide, double thresholdL, double margin) {
    HSL hsl = rgbToHsl(color);
    if (isWhiteSide) {
        if (hsl.l <= thresholdL) hsl.l = std::clamp(thresholdL + margin, 0.0, 1.0);
    } else {
        if (hsl.l >= thresholdL) hsl.l = std::clamp(thresholdL - margin, 0.0, 1.0);
    }
    return hslToRgb(hsl);
}

RGB cursorColor(const RGB& background) {
    constexpr RGB BLACK{0, 0, 0};
    constexpr RGB WHITE{255, 255, 255};
    return (contrastRatio(BLACK, background) >= contrastRatio(WHITE, background)) ? BLACK : WHITE;
}

RGB ensureContrast(const RGB& color, const RGB& background, double minRatio) {
    if (contrastRatio(color, background) >= minRatio) return color;

    HSL hsl = rgbToHsl(color);
    HSL bgHsl = rgbToHsl(background);
    // Push lightness away from the background's lightness, in whichever
    // direction has more room to move, a few steps at a time.
    double direction = (bgHsl.l >= 0.5) ? -1.0 : 1.0;

    RGB attempt = color;
    for (int step = 1; step <= 10; step++) {
        HSL candidate = hsl;
        candidate.l = std::clamp(hsl.l + direction * 0.06 * step, 0.0, 1.0);
        attempt = hslToRgb(candidate);
        if (contrastRatio(attempt, background) >= minRatio) return attempt;
    }
    return attempt; // best effort if we hit the clamp before reaching the target
}

RGB ensureContrastAgainstAll(const RGB& color, const std::vector<RGB>& backgrounds, double minRatio) {
    auto worstRatio = [&](const RGB& c) {
        double worst = 1e18;
        for (const RGB& bg : backgrounds) worst = std::min(worst, contrastRatio(c, bg));
        return worst;
    };

    if (worstRatio(color) >= minRatio) return color;

    HSL hsl = rgbToHsl(color);
    RGB best = color;
    double bestWorst = worstRatio(color);

    // Scan a range of lightness offsets in both directions (not just one,
    // like the single-background version — with several targets pulling
    // in different directions, the "obviously correct" direction isn't
    // always obvious) and keep whichever clears every target first, or
    // failing that, whichever gets closest overall.
    for (int step = -16; step <= 16; step++) {
        if (step == 0) continue;
        HSL candidate = hsl;
        candidate.l = std::clamp(hsl.l + step * 0.04, 0.0, 1.0);
        RGB attempt = hslToRgb(candidate);
        double worst = worstRatio(attempt);
        if (worst >= minRatio) return attempt;
        if (worst > bestWorst) { bestWorst = worst; best = attempt; }
    }
    return best; // best effort — improves on the original even if no
                 // single lightness value clears every target at once
}

} // namespace chess::ui
