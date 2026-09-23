// settings_persistence.cpp
// Chess by ax82l
#include "settings_persistence.hpp"
#include "color_theme.hpp"
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <map>

namespace chess {

std::string settingsFilePath() {
    const char* home = std::getenv("HOME");
    if (!home || std::string(home).empty()) return "";
    return std::string(home) + "/.chess_by_ax82l_settings.txt";
}

namespace {
    std::string shapeToString(ui::PieceShape s) {
        switch (s) {
            case ui::PieceShape::Normal: return "normal";
            case ui::PieceShape::Letter: return "letter";
            case ui::PieceShape::Blindfold: return "blindfold";
        }
        return "normal";
    }
    ui::PieceShape shapeFromString(const std::string& s) {
        if (s == "letter") return ui::PieceShape::Letter;
        if (s == "blindfold") return ui::PieceShape::Blindfold;
        return ui::PieceShape::Normal;
    }
}

bool saveSettings(const Settings& settings) {
    std::string path = settingsFilePath();
    if (path.empty()) return false;

    std::ofstream out(path, std::ios::trunc);
    if (!out.is_open()) return false;

    const ui::Theme& t = settings.theme;
    out << "light_square=" << ui::rgbToHex(t.lightSquare) << "\n";
    out << "dark_square=" << ui::rgbToHex(t.darkSquare) << "\n";
    out << "white_piece=" << ui::rgbToHex(t.whitePiecePreference) << "\n";
    out << "black_piece=" << ui::rgbToHex(t.blackPiecePreference) << "\n";
    out << "piece_shape=" << shapeToString(t.pieceShape) << "\n";
    return out.good();
}

bool loadSettings(Settings& settings) {
    std::string path = settingsFilePath();
    if (path.empty()) return false;

    std::ifstream in(path);
    if (!in.is_open()) return false;

    std::map<std::string, std::string> values;
    std::string line;
    while (std::getline(in, line)) {
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        values[line.substr(0, eq)] = line.substr(eq + 1);
    }
    if (values.empty()) return false;

    ui::Theme& t = settings.theme;
    if (auto it = values.find("light_square"); it != values.end() && ui::isValidHex(it->second)) t.lightSquare = ui::hexToRgb(it->second);
    if (auto it = values.find("dark_square"); it != values.end() && ui::isValidHex(it->second)) t.darkSquare = ui::hexToRgb(it->second);
    if (auto it = values.find("white_piece"); it != values.end() && ui::isValidHex(it->second)) t.whitePiecePreference = ui::hexToRgb(it->second);
    if (auto it = values.find("black_piece"); it != values.end() && ui::isValidHex(it->second)) t.blackPiecePreference = ui::hexToRgb(it->second);
    if (auto it = values.find("piece_shape"); it != values.end()) t.pieceShape = shapeFromString(it->second);
    return true;
}

} // namespace chess
