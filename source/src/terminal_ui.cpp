// terminal_ui.cpp
// Chess by ax82l
#include "terminal_ui.hpp"
#include "version.hpp"
#include <iostream>
#include <sstream>
#include <algorithm>

namespace chess::ui {

namespace {
    constexpr const char* RESET = "\033[0m";
    constexpr const char* BOLD = "\033[1m";
    constexpr const char* HIDE_CURSOR = "\033[?25l";
    constexpr const char* SHOW_CURSOR = "\033[?25h";
    constexpr const char* ENTER_ALT_SCREEN = "\033[?1049h";
    constexpr const char* LEAVE_ALT_SCREEN = "\033[?1049l";
    constexpr const char* CURSOR_HOME = "\033[H";
    constexpr const char* CLEAR_TO_END = "\033[0J";

    std::string glyphFor(const chess::Piece& p, PieceShape shape) {
        if (p.isEmpty()) return " ";
        if (shape == PieceShape::Blindfold) return " ";
        if (shape == PieceShape::Letter) {
            char c = pieceToChar(p.type);
            return std::string(1, p.color == chess::Color::WHITE ? c : (char)tolower(c));
        }
        switch (p.type) {
            case chess::PieceType::KING:   return "\u265A";
            case chess::PieceType::QUEEN:  return "\u265B";
            case chess::PieceType::ROOK:   return "\u265C";
            case chess::PieceType::BISHOP: return "\u265D";
            case chess::PieceType::KNIGHT: return "\u265E";
            case chess::PieceType::PAWN:   return "\u265F";
            default: return " ";
        }
    }

    RGB squareBackground(const Theme& theme, Square sq, const BoardHighlights& hl) {
        bool isLight = (fileOf(sq) + rankOf(sq)) % 2 == 1;
        RGB base = isLight ? theme.lightSquare : theme.darkSquare;

        if (hl.checkSquare.has_value() && *hl.checkSquare == sq) return theme.checkColor();
        if ((hl.lastMoveFrom.has_value() && *hl.lastMoveFrom == sq) ||
            (hl.lastMoveTo.has_value() && *hl.lastMoveTo == sq)) {
            return isLight ? theme.lastMoveLight() : theme.lastMoveDark();
        }
        return base;
    }

    bool isLegalDestination(Square sq, const BoardHighlights& hl) {
        return std::find(hl.legalDestinations.begin(), hl.legalDestinations.end(), sq)
               != hl.legalDestinations.end();
    }

    std::string mainMenuItemLabel(MainMenuItem item) {
        switch (item) {
            case MainMenuItem::NewGame:  return "New Game";
            case MainMenuItem::Analysis: return "Analysis";
            case MainMenuItem::Theme:    return "Theme";
            case MainMenuItem::Settings: return "Settings";
            case MainMenuItem::Help:     return "Help";
            case MainMenuItem::About:    return "About";
            case MainMenuItem::Exit:     return "Exit";
        }
        return "?";
    }

    std::string gameModeLabel(GameMode m) {
        switch (m) {
            case GameMode::PvP: return "PvP";
            case GameMode::PvE: return "PvE";
            case GameMode::EvE: return "EvE";
        }
        return "?";
    }

    // Bottom-bar items for the New Game mode-select screen, contextual to
    // the currently highlighted mode (PvE/EvE add engine-related entries —
    // purely UI placeholders until engine import exists).
    std::vector<std::string> bottomBarItemsFor(GameMode mode) {
        std::vector<std::string> items = {"Game rules", "Edit board", "Flip board"};
        if (mode == GameMode::PvE) items.push_back("Choose engine");
        if (mode == GameMode::EvE) { items.push_back("White engine"); items.push_back("Black engine"); }
        return items;
    }

    // Right-hand technical panel placeholder lines — reserved space for
    // engine selection, depth, and the evaluation bar once an engine is
    // actually wired in (v0.2.0 is UI-only here).
    std::vector<std::string> technicalPanelLines(const AppContext& ctx) {
        std::vector<std::string> lines;
        lines.push_back("Analysis engine: none");
        lines.push_back("Depth: -");
        lines.push_back("Eval: --");
        lines.push_back("[--------------------]");
        lines.push_back("");
        if (ctx.state == AppState::InGame) {
            lines.push_back("White: Human");
            lines.push_back("Black: Human");
        }
        return lines;
    }

    void printPanelLine(std::ostream& out, const std::vector<std::string>& panel, size_t row) {
        out << "    ";
        if (row < panel.size()) out << panel[row];
    }

    std::string versionString() {
        return std::to_string(CHESS_TUI_VERSION_MAJOR) + "." +
               std::to_string(CHESS_TUI_VERSION_MINOR) + "." +
               std::to_string(CHESS_TUI_VERSION_PATCH);
    }

    void renderMainMenu(const AppContext& ctx, std::ostringstream& out) {
        out << " Chess by ax82l  v" << versionString() << "\n\n";

        if (!ctx.menu.inModeSelect) {
            static constexpr MainMenuItem kItems[] = {
                MainMenuItem::NewGame, MainMenuItem::Analysis, MainMenuItem::Theme,
                MainMenuItem::Settings, MainMenuItem::Help, MainMenuItem::About, MainMenuItem::Exit
            };
            for (MainMenuItem item : kItems) {
                bool selected = (item == ctx.menu.rootSelection);
                out << (selected ? "  > " : "    ") << (selected ? BOLD : "") << mainMenuItemLabel(item)
                    << (selected ? RESET : "") << "\n";
            }
            out << "\n Arrows to move, Enter to select, T to type a command.\n";
            return;
        }

        // Mode-select sub-screen
        out << " New Game\n\n  ";
        for (GameMode m : {GameMode::PvP, GameMode::PvE, GameMode::EvE}) {
            bool selected = (m == ctx.menu.modeSelection) && ctx.menu.bottomBarIndex < 0;
            bool current = (m == ctx.menu.modeSelection);
            if (selected) out << BOLD << "[" << gameModeLabel(m) << "]" << RESET;
            else if (current) out << "[" << gameModeLabel(m) << "]";
            else out << " " << gameModeLabel(m) << " ";
            out << "   ";
        }
        out << "\n\n";

        std::vector<std::string> bottomItems = bottomBarItemsFor(ctx.menu.modeSelection);
        out << " ";
        for (size_t i = 0; i < bottomItems.size(); i++) {
            bool selected = (ctx.menu.bottomBarIndex == static_cast<int>(i));
            out << (selected ? BOLD : "") << (selected ? "[" : " ") << bottomItems[i]
                << (selected ? "]" : " ") << (selected ? RESET : "") << "   ";
        }
        out << "\n\n Arrows to move, Enter to select, Escape to go back, T to type a command.\n";
    }

    void renderBoardScreen(const AppContext& ctx, const Board& board, const BoardHighlights& hl,
                            std::ostringstream& out) {
        const Theme& theme = ctx.settings.theme;
        std::vector<std::string> panel = technicalPanelLines(ctx);

        out << " Chess by ax82l  |  " << appStateName(ctx.state);
        if (ctx.settingsOpen) out << "  [Settings open]";
        out << "\n\n";

        for (int i = 0; i < 8; i++) {
            int rank = ctx.whiteAtBottom ? (7 - i) : i;
            out << " " << (rank + 1) << " ";
            for (int j = 0; j < 8; j++) {
                int file = ctx.whiteAtBottom ? j : (7 - j);
                Square sq = makeSquare(file, rank);
                Piece p = board.pieceAt(sq);

                RGB bg = squareBackground(theme, sq, hl);
                bool isCursor = hl.cursorSquare.has_value() && *hl.cursorSquare == sq;
                bool isSelected = hl.selectedSquare.has_value() && *hl.selectedSquare == sq;

                out << ansiBg(bg);
                std::string leftMark = " ", rightMark = " ";
                if (isCursor || isSelected) {
                    RGB markColor = cursorColor(bg);
                    leftMark = ansiFg(markColor) + BOLD + (isSelected ? "{" : "[") + RESET + ansiBg(bg);
                    rightMark = ansiFg(markColor) + BOLD + (isSelected ? "}" : "]") + RESET + ansiBg(bg);
                }

                if (p.isEmpty() && isLegalDestination(sq, hl)) {
                    RGB dot = theme.legalMoveDot();
                    out << leftMark << ansiFg(dot) << "\u25CF" << ansiBg(bg) << rightMark;
                } else {
                    RGB fg = (p.color == Color::WHITE) ? theme.whitePieceColor() : theme.blackPieceColor();
                    out << leftMark << ansiFg(fg) << glyphFor(p, theme.pieceShape) << ansiBg(bg) << rightMark;
                }
                out << RESET;
            }
            printPanelLine(out, panel, static_cast<size_t>(i));
            out << "\n";
        }
        out << "   ";
        for (int j = 0; j < 8; j++) {
            char file = ctx.whiteAtBottom ? ('a' + j) : ('h' - j);
            out << " " << file << " ";
        }
        out << "\n\n";
    }
}

void initScreen() {
    std::cout << ENTER_ALT_SCREEN << HIDE_CURSOR << std::flush;
}

void shutdownScreen() {
    std::cout << SHOW_CURSOR << LEAVE_ALT_SCREEN << std::flush;
}

void renderFrame(const AppContext& ctx, const Board& board, const BoardHighlights& hl) {
    std::ostringstream out;
    out << CURSOR_HOME << CLEAR_TO_END;

    if (ctx.state == AppState::MainMenu && !ctx.settingsOpen) {
        renderMainMenu(ctx, out);
    } else {
        renderBoardScreen(ctx, board, hl, out);
    }

    // Single status line — no multi-sentence banners. Command output,
    // move-result text ("Check, Black to move"), and errors all land here.
    if (!ctx.statusMessage.empty()) {
        out << " " << ctx.statusMessage << "\n";
    }

    if (ctx.drawOfferPending) {
        out << " Draw offered — type y or n.\n";
    }

    out << "\n> " << std::flush;
    std::cout << out.str() << std::flush;
}

} // namespace chess::ui
