// terminal_ui.cpp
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
#include "terminal_ui.hpp"
#include "puzzle_ui.hpp"
#include "content_text.hpp"
#include "engine_slots.hpp"
#include "settings_overlay.hpp"
#include "device_info.hpp"
#include "number_format.hpp"
#include "time_control.hpp"
#include "debug_panel.hpp"
#include <cstdlib>
#include <sys/ioctl.h>
#include <unistd.h>
#include <chrono>
#include <iostream>
#include <sstream>
#include <algorithm>

namespace chess::ui {

namespace {
    constexpr const char* RESET = "\033[0m";
    constexpr const char* BOLD = "\033[1m";
    constexpr const char* DIM = "\033[2m";
    constexpr const char* REVERSE = "\033[7m";
    constexpr const char* FG_DEFAULT = "\033[39m";
    constexpr const char* FG_RED = "\033[31m";
    constexpr const char* FG_GREEN = "\033[32m";
    constexpr const char* HIDE_CURSOR = "\033[?25l";
    constexpr const char* SHOW_CURSOR = "\033[?25h";
    constexpr const char* ENTER_ALT_SCREEN = "\033[?1049h";
    constexpr const char* LEAVE_ALT_SCREEN = "\033[?1049l";
    constexpr const char* CURSOR_HOME = "\033[H";
    constexpr const char* CLEAR_TO_END = "\033[0J";
    std::string lastFrame_;
    bool frameValid_ = false;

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
        if ((hl.hintFrom.has_value() && *hl.hintFrom == sq) ||
            (hl.hintTo.has_value() && *hl.hintTo == sq)) {
            return theme.hintColor();
        }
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

    std::string colorizeState(bool on) {
        return on ? (std::string("\033[32m") + "ON" + FG_DEFAULT) : (std::string(FG_RED) + "OFF" + FG_DEFAULT);
    }

    std::string styleSelected(const std::string& text) {
        return std::string(BOLD) + REVERSE + text + RESET;
    }

    std::string styleDim(const std::string& text) {
        return std::string(DIM) + text + RESET;
    }

    std::string menuItem(const std::string& label, bool selected) {
        return selected ? ("  > " + styleSelected(label)) : ("    " + styleDim(label));
    }

    std::string panelItem(const std::string& label, bool panelFocused, bool selected) {
        if (!panelFocused) return "  " + label;
        return selected ? ("> " + styleSelected(label)) : ("  " + styleDim(label));
    }

    std::string spinLabel(const UciOptionSpec& spec, const std::string& value) {
        std::string shown = value;
        try { shown = withThousands(std::stoll(value)); } catch (...) {}
        long long recommended = 0;
        if (isThreadsOption(spec.name)) recommended = recommendedThreads(deviceInfo());
        else if (isHashOption(spec.name)) recommended = recommendedHashMb(deviceInfo());
        std::string range = withThousands(spec.min) + "..";
        if (spec.max > spec.min && recommended > 0) {
            recommended = std::clamp(recommended, static_cast<long long>(spec.min), static_cast<long long>(spec.max));
            range += withThousands(recommended) + "..";
        }
        range += withThousands(spec.max);
        return spec.name + ": " + shown + "  (" + range + ")";
    }

    std::string mainMenuItemLabel(MainMenuItem item) {
        switch (item) {
            case MainMenuItem::NewGame:  return "New Game";
            case MainMenuItem::Analysis: return "Analysis";
            case MainMenuItem::Puzzles:  return "Puzzles";
            case MainMenuItem::Theme:    return "Theme";
            case MainMenuItem::Settings: return "Engine Settings";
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

    std::vector<std::string> bottomBarItemsFor(const AppContext& ctx, GameMode mode) {
        std::vector<std::string> items;
        for (ModeBarRow row : modeBarRows(mode)) {
            switch (row) {
                case ModeBarRow::Play:        items.push_back("Play"); break;
                case ModeBarRow::GameRules:   items.push_back("Game rules"); break;
                case ModeBarRow::TimeControl: items.push_back("Time control: " + ctx.timeControl.summary()); break;
                case ModeBarRow::EditBoard:   items.push_back("Edit board"); break;
                case ModeBarRow::FlipBoard:   items.push_back("Flip board: " + colorizeState(ctx.autoFlipForMover)); break;
                case ModeBarRow::ChooseEngine: {
                    std::string engineLabel = "Choose engine";
                    if (const EngineInfo* e = ctx.engineManager.find(ctx.pveEngineId)) {
                        engineLabel = "Engine: " + (e->queried ? e->displayName : e->id);
                    }
                    items.push_back(engineLabel);
                    break;
                }
                case ModeBarRow::PlayAs:
                    items.push_back(std::string("Play as: ") + (ctx.pveHumanIsWhite ? "White" : "Black"));
                    break;
                case ModeBarRow::WhiteEngine: {
                    std::string w = "White engine";
                    if (const EngineInfo* e = ctx.engineManager.find(ctx.eveWhiteEngineId)) {
                        w = "White: " + (e->queried ? e->displayName : e->id);
                    }
                    items.push_back(w);
                    break;
                }
                case ModeBarRow::BlackEngine: {
                    std::string b = "Black engine";
                    if (const EngineInfo* e = ctx.engineManager.find(ctx.eveBlackEngineId)) {
                        b = "Black: " + (e->queried ? e->displayName : e->id);
                    }
                    items.push_back(b);
                    break;
                }
                case ModeBarRow::Exit:        items.push_back("Exit"); break;
            }
        }
        return items;
    }

    int terminalColumns() {
        struct winsize ws {};
        if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0) return ws.ws_col;
        if (const char* env = std::getenv("COLUMNS")) {
            int v = std::atoi(env);
            if (v > 0) return v;
        }
        return 0;
    }

    int terminalRows() {
        struct winsize ws {};
        if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_row > 0) return ws.ws_row;
        return 0;
    }

    size_t visibleWidth(const std::string& text) {
        size_t width = 0;
        for (size_t i = 0; i < text.size(); i++) {
            unsigned char c = static_cast<unsigned char>(text[i]);
            if (c == 0x1B && i + 1 < text.size() && text[i + 1] == '[') {
                i += 2;
                while (i < text.size() && !(text[i] >= '@' && text[i] <= '~')) i++;
                continue;
            }
            if ((c & 0xC0) != 0x80) width++;
        }
        return width;
    }

    struct DebugLayout {
        std::vector<std::string> beside;
        std::vector<std::string> below;
        size_t column = 0;
    };

    constexpr size_t kBoardColumns = 31;
    constexpr size_t kBoardRows = 8;

    DebugLayout layoutDebug(const AppContext& ctx, const Board& board, const std::vector<std::string>& sideLines) {
        DebugLayout layout;
        if (!ctx.debug.panel) return layout;
        int cols = terminalColumns();
        debug::PanelContent content = debug::buildPanel(ctx, board, cols, terminalRows());
        size_t panelWidth = 18;
        for (size_t i = 0; i < sideLines.size() && i < kBoardRows; i++) panelWidth = std::max(panelWidth, visibleWidth(sideLines[i]));
        bool fits = cols > 0 && static_cast<size_t>(cols) >= kBoardColumns + panelWidth + 2 + debug::kSideWidth;
        size_t sideCount = content.side.size();
        if (fits) {
            layout.column = panelWidth + 2;
            for (size_t i = 0; i < sideCount && i < kBoardRows; i++) layout.beside.push_back(debug::clipToColumns(content.side[i], debug::kSideWidth));
            for (size_t i = kBoardRows; i < sideCount; i++) layout.below.push_back(content.side[i]);
        } else {
            layout.below = content.side;
        }
        for (const std::string& line : content.wide) layout.below.push_back(line);
        return layout;
    }

    void appendDebugBelow(std::ostringstream& out, const DebugLayout& layout) {
        if (layout.below.empty() && layout.beside.empty()) return;
        for (const std::string& line : layout.below) out << " " << DIM << line << RESET << "\n";
        out << "\n";
    }

    void drawBoardGrid(const AppContext& ctx, const Board& board, const BoardHighlights& hl, std::ostringstream& out,
                        const std::vector<std::string>& sideLines, const DebugLayout* dbg = nullptr) {
        const Theme& theme = ctx.settings.theme;
        bool showCoords = theme.showCoordinates;
        for (int i = 0; i < 8; i++) {
            int rank = ctx.whiteAtBottom ? (7 - i) : i;
            if (showCoords) out << " " << (rank + 1) << " ";
            else out << "   ";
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

                    bool isCaptureTarget = !p.isEmpty() && isLegalDestination(sq, hl);
                    if (isCaptureTarget && !isCursor && !isSelected) {
                        RGB dot = theme.legalMoveDot();
                        leftMark = ansiFg(dot) + BOLD + "[" + RESET + ansiBg(bg);
                        rightMark = ansiFg(dot) + BOLD + "]" + RESET + ansiBg(bg);
                    }
                    out << leftMark << ansiFg(fg) << glyphFor(p, theme.pieceShape) << ansiBg(bg) << rightMark;
                }
                out << RESET;
            }
            out << "    ";
            size_t usedWidth = 0;
            if (static_cast<size_t>(i) < sideLines.size()) {
                out << sideLines[i];
                usedWidth = visibleWidth(sideLines[i]);
            }
            if (dbg && static_cast<size_t>(i) < dbg->beside.size()) {
                out << std::string(dbg->column > usedWidth ? dbg->column - usedWidth : 1, ' ')
                    << DIM << dbg->beside[i] << RESET;
            }
            out << "\n";
        }
        if (showCoords) {
            out << "   ";
            for (int j = 0; j < 8; j++) {
                char file = ctx.whiteAtBottom ? ('a' + j) : ('h' - j);
                out << " " << file << " ";
            }
        }
        out << "\n\n";
    }

    void renderMainMenuRoot(const AppContext& ctx, std::ostringstream& out) {
        out << " Chess by ax82l  v" << content::versionString() << "\n\n";
        static constexpr MainMenuItem kItems[] = {
            MainMenuItem::NewGame, MainMenuItem::Analysis, MainMenuItem::Puzzles, MainMenuItem::Theme,
            MainMenuItem::Settings, MainMenuItem::Help, MainMenuItem::About, MainMenuItem::Exit
        };
        for (MainMenuItem item : kItems) {
            bool selected = (item == ctx.menu.rootSelection);
            out << menuItem(mainMenuItemLabel(item), selected) << "\n";
        }
        out << "\n";
    }

    void renderModeSelect(const AppContext& ctx, std::ostringstream& out) {
        out << " New Game\n\n  ";
        for (GameMode m : {GameMode::PvP, GameMode::PvE, GameMode::EvE}) {
            bool selected = (m == ctx.menu.modeSelection) && ctx.menu.modeBarIndex < 0;
            bool current = (m == ctx.menu.modeSelection);
            if (selected) out << styleSelected("[" + gameModeLabel(m) + "]");
            else if (current) out << "[" << gameModeLabel(m) << "]";
            else out << styleDim(" " + gameModeLabel(m) + " ");
            out << "   ";
        }
        out << "\n\n";
        std::vector<std::string> items = bottomBarItemsFor(ctx, ctx.menu.modeSelection);
        for (size_t i = 0; i < items.size(); i++) {
            bool selected = (ctx.menu.modeBarIndex == static_cast<int>(i));
            out << menuItem(items[i], selected) << "\n";
        }
    }

    void renderThemeScreen(const AppContext& ctx, std::ostringstream& out) {
        const Theme& t = ctx.settings.theme;
        std::vector<std::string> labels = {
            "Square (light): " + rgbToHex(t.lightSquare),
            "Square (dark):  " + rgbToHex(t.darkSquare),
            "Piece (white):  " + rgbToHex(t.whitePiecePreference),
            "Piece (black):  " + rgbToHex(t.blackPiecePreference),
            "Piece shape:    " + std::string(t.pieceShape == PieceShape::Normal ? "normal"
                                             : t.pieceShape == PieceShape::Letter ? "letter" : "blindfold"),
            "Show coordinates: " + colorizeState(t.showCoordinates),
            "Exit"
        };

        out << " Theme\n\n";

        const ThemePreviewState& preview = ctx.menu.themePreview;
        BoardHighlights previewHl;
        Board fallback; fallback.setStartPosition();
        const Board* previewBoard = &fallback;
        if (preview.initialized) {
            if (preview.showingAfter) {
                previewBoard = &preview.afterBoard;
                previewHl.lastMoveFrom = preview.moveFrom;
                previewHl.lastMoveTo = preview.moveTo;
                previewHl.checkSquare = preview.checkedKingSquare;
            } else {
                previewBoard = &preview.beforeBoard;
            }
        }
        std::vector<std::string> blank;
        drawBoardGrid(ctx, *previewBoard, previewHl, out, blank);

        for (size_t i = 0; i < labels.size(); i++) {
            bool selected = (static_cast<int>(i) == ctx.menu.themeList.index);
            out << menuItem(labels[i], selected) << "\n";
        }
        if (ctx.menu.themeEditingField) {
            out << "\n Type a hex color and press Enter (Escape cancels): ";
        }
    }

    void renderSettingsScreen(const AppContext& ctx, std::ostringstream& out) {
        const auto& ui_ = ctx.engineSettingsUi;
        using PickTarget = EngineSettingsOverlay::PickTarget;
        if (ui_.pane == EngineSettingsPane::EngineList) {
            switch (ui_.pickTarget) {
                case PickTarget::PveOpponent: out << " Choose an engine to play against\n\n"; break;
                case PickTarget::EveWhite:    out << " Choose White's engine\n\n"; break;
                case PickTarget::EveBlack:    out << " Choose Black's engine\n\n"; break;
                case PickTarget::Analysis:    out << " Choose the Analysis engine\n\n"; break;
                default:                      out << " Engine Settings\n\n"; break;
            }
            const auto& engines = ctx.engineManager.engines();
            out << " " << deviceSummaryLine(deviceInfo()) << "\n\n";
            if (ui_.pickTarget != PickTarget::None) out << " Enter: select    Right: engine settings\n\n";
            else out << " Enter or Right: engine settings\n\n";
            if (engines.empty()) {
                out << " No engines found.\n";
                out << " Drop UCI engine executables into:\n";
                out << "   " << ctx.engineManager.enginesFolderPath() << "\n\n";
            }
            int row = 0;
            for (const auto& e : engines) {
                bool selected = (row == ui_.engineList.index);
                std::string label = (e.queried ? e.displayName : e.id);
                if (e.builtin) label += " [built-in]";
                if (e.id == ctx.engineManager.defaultEngineId()) label += " (default)";
                if (ctx.activeEngineSession && ctx.activeEngineSession->info().id == e.id
                    && !ctx.activeEngineSession->alive()) {
                    label += "  — disconnected";
                }
                out << menuItem(label, selected) << "\n";
                row++;
            }
            bool onRescan = (row == ui_.engineList.index);
            out << menuItem("Rescan engines folder", onRescan) << "\n";
            row++;
            bool onExit = (row == ui_.engineList.index);
            out << menuItem("Exit", onExit) << "\n";
        } else {
            const EngineInfo* engine = nullptr;
            for (const auto& e : ctx.engineManager.engines()) if (e.id == ui_.openEngineId) { engine = &e; break; }
            if (!engine) { out << " Engine Settings\n\n (engine no longer available)\n"; return; }

            out << " " << engine->displayName;
            if (!engine->author.empty()) out << "  —  " << engine->author;
            out << "\n " << deviceSummaryLine(deviceInfo()) << "\n\n";
            if (engine->options.empty()) {
                out << " This engine advertises no configurable UCI options.\n\n";
            }
            auto values = ctx.engineManager.optionValuesFor(engine->id);
            EngineSlot slot = slotForPickTarget(ui_.pickTarget);
            EngineGameSettings gs = loadSlotSettings(slot);
            std::vector<std::string> specialLabels = {
                "Depth (" + engineSlotLabel(slot) + "): " + (gs.depth == 0 ? std::string("unlimited") : std::to_string(gs.depth)),
                "Think time (" + engineSlotLabel(slot) + "): " + (gs.thinkTimeMs == 0 ? std::string("unlimited") : std::to_string(gs.thinkTimeMs) + " ms"),
                "Show engine info: " + colorizeState(gs.showInfo)
            };
            if (gs.showInfo) specialLabels.push_back("Info time source: " + engineTimeSourceLabel(gs.timeSource));
            int row = 0;
            for (const std::string& label : specialLabels) {
                bool selected = (row == ui_.optionList.index);
                out << menuItem(label, selected) << "\n";
                row++;
            }
            out << "\n";
            for (const auto& spec : engine->options) {
                bool selected = (row == ui_.optionList.index);
                std::string value = values.count(spec.name) ? values.at(spec.name) : spec.defaultValue;
                std::string label;
                switch (spec.type) {
                    case UciOptionType::Check:
                        label = spec.name + ": " + colorizeState(value == "true");
                        break;
                    case UciOptionType::Spin:
                        label = spinLabel(spec, value);
                        break;
                    case UciOptionType::Combo:
                        label = spec.name + ": " + value + "  (Left/Right to cycle)";
                        break;
                    case UciOptionType::Button:
                        label = spec.name + "  (Enter to trigger)";
                        break;
                    case UciOptionType::String:
                        label = spec.name + ": " + value;
                        break;
                }
                out << menuItem(label, selected) << "\n";
                row++;
            }
            bool onDefault = (row == ui_.optionList.index);
            std::string defLabel;
            if (ui_.pickTarget != PickTarget::None) {
                defLabel = "Select this engine for " + engineSlotLabel(slot);
            } else {
                defLabel = (engine->id == ctx.engineManager.defaultEngineId())
                    ? "Default engine (this one)" : "Set as default engine";
            }
            out << menuItem(defLabel, onDefault) << "\n";
            row++;
            bool onBack = (row == ui_.optionList.index);
            out << menuItem("Back", onBack) << "\n";
        }
    }

    std::vector<std::string> gameRulesLabels(const AppContext& ctx) {
        std::vector<std::string> labels;
        for (GameRuleRow row : gameRulesRows(ctx.menu.modeSelection)) {
            switch (row) {
                case GameRuleRow::ShowLegalMoves:    labels.push_back("Show legal moves: " + colorizeState(ctx.rules.showLegalMoves)); break;
                case GameRuleRow::ShowAllLegalMoves: labels.push_back("Show all legal moves: " + colorizeState(ctx.rules.showAllLegalMoves)); break;
                case GameRuleRow::FiftyMove:         labels.push_back("Fifty-move rule: " + colorizeState(ctx.rules.fiftyMoveRule)); break;
                case GameRuleRow::Threefold:         labels.push_back("Threefold repetition: " + colorizeState(ctx.rules.threefoldRepetition)); break;
                case GameRuleRow::Hints:             labels.push_back("Hints: " + colorizeState(ctx.rules.hintsEnabled)); break;
                case GameRuleRow::UndoRedo:          labels.push_back("Undo/Redo: " + colorizeState(ctx.rules.undoRedoEnabled)); break;
                case GameRuleRow::Save:              labels.push_back("Save rules"); break;
                case GameRuleRow::Load:              labels.push_back("Load rules"); break;
                case GameRuleRow::Exit:              labels.push_back("Exit"); break;
            }
        }
        return labels;
    }

    void renderGameRulesScreen(const AppContext& ctx, std::ostringstream& out) {
        std::vector<std::string> labels = gameRulesLabels(ctx);
        out << " Game Rules\n\n";
        for (size_t i = 0; i < labels.size(); i++) {
            bool selected = (static_cast<int>(i) == ctx.menu.gameRulesList.index);
            out << menuItem(labels[i], selected) << "\n";
        }
    }

    std::string textButton(const std::string& label, bool selected) {
        return selected ? (" " + styleSelected(label)) : (" " + styleDim(label));
    }

    void renderTextPage(const AppContext& ctx, const std::vector<std::string>& lines, std::ostringstream& out) {
        out << textButton("[ Exit ]", ctx.menu.textAtExit) << "\n\n";
        int maxScroll = std::max(0, static_cast<int>(lines.size()) - TEXT_PAGE_VIEWPORT);
        int top = std::clamp(ctx.menu.textScrollTop, 0, maxScroll);
        for (int i = 0; i < TEXT_PAGE_VIEWPORT; i++) {
            int idx = top + i;
            out << " " << (idx < static_cast<int>(lines.size()) ? lines[idx] : "") << "\n";
        }
    }

    void renderAboutScreen(const AppContext& ctx, std::ostringstream& out) {
        const auto& lines = content::aboutLines();
        out << textButton("[ Exit ]", ctx.menu.textAtExit) << "\n";
        out << textButton("[ View Full License ]", ctx.menu.aboutAtLicenseLink) << "\n\n";
        int maxScroll = std::max(0, static_cast<int>(lines.size()) - TEXT_PAGE_VIEWPORT);
        int top = std::clamp(ctx.menu.textScrollTop, 0, maxScroll);
        for (int i = 0; i < TEXT_PAGE_VIEWPORT; i++) {
            int idx = top + i;
            out << " " << (idx < static_cast<int>(lines.size()) ? lines[idx] : "") << "\n";
        }
    }

    void renderConfirm(const AppContext& ctx, std::ostringstream& out) {
        out << "\n\n   " << ctx.confirm.prompt << "\n\n   ";
        out << (ctx.confirm.index == 0 ? styleSelected("[Yes]") : styleDim(" Yes ")) << "   ";
        out << (ctx.confirm.index == 1 ? styleSelected("[No]") : styleDim(" No ")) << "\n";
    }

    std::string promotionName(PieceType t) {
        switch (t) {
            case PieceType::QUEEN:  return "Queen";
            case PieceType::ROOK:   return "Rook";
            case PieceType::BISHOP: return "Bishop";
            case PieceType::KNIGHT: return "Knight";
            default: return "?";
        }
    }

    void renderPromotionPicker(const AppContext& ctx, std::ostringstream& out) {
        out << "\n Promote to:  ";
        for (size_t i = 0; i < ctx.promotion.options.size(); i++) {
            std::string label = promotionName(ctx.promotion.options[i]);
            if (static_cast<int>(i) == ctx.promotion.index) out << styleSelected("[" + label + "]");
            else out << styleDim(" " + label + " ");
            out << " ";
        }
        out << "\n Left/Right + Enter, or press Q R B N.\n";
    }

    void renderChatPromptSuffix(const AppContext& ctx, std::ostringstream& out) {
        if (ctx.chatOpen) out << "\n> " << ctx.chatBuffer << "_";
    }

    std::string formatInfoValue(const std::string& key, const std::string& raw) {
        try {
            if (key == "time") {
                std::ostringstream s; s.setf(std::ios::fixed); s.precision(2);
                s << std::stod(raw) / 1000.0 << " s";
                return s.str();
            }
            if (key == "nps") {
                double v = std::stod(raw);
                std::ostringstream s; s.setf(std::ios::fixed); s.precision(1);
                if (v >= 1e6) { s << v / 1e6 << "M"; return s.str(); }
                if (v >= 1e3) { s << v / 1e3 << "k"; return s.str(); }
                return withThousands(static_cast<long long>(v));
            }
            if (key == "hashfull" || key == "cpuload") {
                std::ostringstream s; s.setf(std::ios::fixed); s.precision(0);
                s << std::stod(raw) / 10.0 << "%";
                return s.str();
            }
            if (key == "nodes" || key == "tbhits" || key == "sbhits") return withThousands(std::stoll(raw));
        } catch (...) {}
        return raw;
    }

    std::string infoLabel(const std::string& key) {
        if (key == "depth") return "Depth";
        if (key == "seldepth") return "SelDepth";
        if (key == "time") return "Time";
        if (key == "nodes") return "Nodes";
        if (key == "nps") return "NPS";
        if (key == "hashfull") return "Hash";
        if (key == "tbhits") return "TB hits";
        if (key == "cpuload") return "CPU load";
        if (key == "currmove") return "Move";
        if (key == "wdl") return "WDL";
        std::string label = key;
        if (!label.empty()) label[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(label[0])));
        return label;
    }

    std::string infoRow(const std::string& label, const std::string& value) {
        std::string padded = label;
        while (padded.size() < 12) padded += ' ';
        return padded + value;
    }

    std::vector<std::string> engineInfoBlock(const std::string& sideName, const UciEngine& engine, bool engineIsBlack,
                                              EngineTimeSource timeSource) {
        std::vector<std::string> lines;
        lines.push_back(sideName + " - " + engine.name());

        const auto& fields = engine.infoFields();
        auto valueOf = [&](const std::string& key) -> const std::string* {
            for (const auto& f : fields) if (f.first == key) return &f.second;
            return nullptr;
        };
        std::vector<std::string> priority = {"depth", "seldepth", "@eval", "time", "nodes", "nps", "hashfull"};
        std::vector<std::string> shown;
        for (const std::string& key : priority) {
            if (key == "@eval") {
                const EngineLiveInfo& live = engine.liveInfo();
                double sign = engineIsBlack ? -1.0 : 1.0;
                if (live.scoreMate) {
                    int m = static_cast<int>(*live.scoreMate * sign);
                    lines.push_back(infoRow("Evaluation", "#" + std::to_string(m)));
                } else if (live.scoreCp) {
                    std::ostringstream s; s.setf(std::ios::fixed); s.precision(2);
                    double cp = *live.scoreCp * sign;
                    s << (cp >= 0 ? "+" : "") << cp;
                    lines.push_back(infoRow("Evaluation", s.str()));
                }
                continue;
            }
            if (key == "time") {
                std::optional<std::string> raw;
                if (timeSource == EngineTimeSource::Engine) {
                    if (const std::string* v = valueOf("time")) raw = *v;
                } else if (engine.hasSearched()) {
                    long long ms = (timeSource == EngineTimeSource::Ui) ? engine.uiElapsedMs() : engine.hybridElapsedMs();
                    raw = std::to_string(ms);
                }
                if (raw) lines.push_back(infoRow(infoLabel(key), formatInfoValue(key, *raw)));
                shown.push_back(key);
                continue;
            }
            if (const std::string* v = valueOf(key)) {
                lines.push_back(infoRow(infoLabel(key), formatInfoValue(key, *v)));
                shown.push_back(key);
            }
        }
        for (const auto& f : fields) {
            if (std::find(shown.begin(), shown.end(), f.first) != shown.end()) continue;
            lines.push_back(infoRow(infoLabel(f.first), formatInfoValue(f.first, f.second)));
        }
        return lines;
    }

    std::string clockLine(const AppContext& ctx, Color side) {
        auto now = std::chrono::steady_clock::now();
        long long ms = ctx.clock.remainingMs(side, now);
        bool active = ctx.result == GameResult::ONGOING && ctx.clock.running() && ctx.clock.turn() == side;
        std::string label = (side == Color::WHITE) ? "White" : "Black";
        std::string text = " " + label + "  " + formatClockMs(ms);
        long long inc = ctx.clock.incrementMs(side);
        if (inc > 0) text += "  " + formatIncrementMs(inc);
        if (active) text = "\033[1m" + text + RESET;
        if (ms <= 10000) text = std::string(FG_RED) + text + RESET;
        return text + (active ? "  <" : "");
    }

    void renderGameScreen(const AppContext& ctx, const Board& board, const BoardHighlights& hl, std::ostringstream& out) {
        out << " Chess by ax82l  |  In Game\n\n";

        std::vector<std::string> panel;
        std::vector<std::string> actionLabels = gameActionLabels(ctx);
        for (size_t i = 0; i < actionLabels.size(); i++) {
            bool selected = ctx.gameMenu.focused && ctx.gameMenu.list.index == static_cast<int>(i);
            panel.push_back(panelItem(actionLabels[i], ctx.gameMenu.focused, selected));
        }
        bool showClock = ctx.clock.enabled();
        Color bottomSide = ctx.whiteAtBottom ? Color::WHITE : Color::BLACK;
        std::vector<std::vector<std::string>> infoBlocks;
        if (ctx.currentGameMode != GameMode::PvP) {
            auto addBlock = [&](const std::unique_ptr<UciEngine>& engine, const std::string& side, bool isBlack) {
                if (!engine) return;
                EngineSlot slot = (ctx.currentGameMode == GameMode::EvE)
                    ? (isBlack ? EngineSlot::EveBlack : EngineSlot::EveWhite)
                    : EngineSlot::Pve;
                EngineGameSettings slotSettings = loadSlotSettings(slot);
                if (!slotSettings.showInfo) return;
                infoBlocks.push_back(engineInfoBlock(side, *engine, isBlack, slotSettings.timeSource));
            };
            addBlock(ctx.gameEngineWhite, "White", false);
            addBlock(ctx.gameEngineBlack, "Black", true);
        }

        DebugLayout dbg = layoutDebug(ctx, board, panel);
        if (showClock) out << clockLine(ctx, opposite(bottomSide)) << "\n\n";
        drawBoardGrid(ctx, board, hl, out, panel, &dbg);
        if (showClock) out << clockLine(ctx, bottomSide) << "\n\n";

        if (!infoBlocks.empty()) {
            constexpr size_t kColumnWidth = 36;
            size_t rows = 0;
            for (const auto& block : infoBlocks) rows = std::max(rows, block.size());
            out << " ENGINE INFO\n";
            for (size_t r = 0; r < rows; r++) {
                out << " ";
                for (size_t c = 0; c < infoBlocks.size(); c++) {
                    std::string cell = r < infoBlocks[c].size() ? infoBlocks[c][r] : "";
                    if (c + 1 < infoBlocks.size()) while (cell.size() < kColumnWidth) cell += ' ';
                    out << cell;
                }
                out << "\n";
            }
            out << "\n";
        }

        appendDebugBelow(out, dbg);
        if (!ctx.statusMessage.empty()) out << " " << ctx.statusMessage << "\n";
    }

    void renderEditorScreen(const AppContext& ctx, const Board& board, const BoardHighlights& hl, std::ostringstream& out) {
        out << " Chess by ax82l  |  Editor\n\n";

        if (ctx.editorCastling.active) {
            std::vector<std::string> labels = {
                "White O-O:   " + colorizeState(board.castleRightWK()),
                "White O-O-O: " + colorizeState(board.castleRightWQ()),
                "Black O-O:   " + colorizeState(board.castleRightBK()),
                "Black O-O-O: " + colorizeState(board.castleRightBQ()),
                "Exit"
            };
            out << " Castling rights  (raw permissions — not tied to rook position)\n\n";
            for (size_t i = 0; i < labels.size(); i++) {
                bool selected = (static_cast<int>(i) == ctx.editorCastling.list.index);
                out << menuItem(labels[i], selected) << "\n";
            }
            if (!ctx.statusMessage.empty()) out << " " << ctx.statusMessage << "\n";
            return;
        }

        std::vector<std::string> blank;
        DebugLayout dbg = layoutDebug(ctx, board, blank);
        drawBoardGrid(ctx, board, hl, out, blank, &dbg);
        appendDebugBelow(out, dbg);

        auto rowLine = [&](int row, const std::vector<std::string>& cells) {
            out << " ";
            for (size_t c = 0; c < cells.size(); c++) {
                bool selected = ctx.editorPalette.focused && ctx.editorPalette.row == row &&
                                ctx.editorPalette.col == static_cast<int>(c);
                if (selected) out << styleSelected("[" + cells[c] + "]");
                else if (ctx.editorPalette.focused) out << styleDim(" " + cells[c] + " ");
                else out << " " << cells[c] << " ";
                out << " ";
            }
            out << "\n";
        };
        rowLine(0, {"K","Q","R","B","N","P"});
        rowLine(1, {"k","q","r","b","n","p"});
        rowLine(2, {"Trash","ClearAll","Reset","ImportFEN","Save","Castling","Exit"});

        if (ctx.editorPalette.trashArmed) out << " Armed: Trash (Enter on a square removes its piece)\n";
        else if (ctx.editorPalette.armedPiece.has_value()) {
            Piece p = *ctx.editorPalette.armedPiece;
            out << " Armed: " << (p.color == Color::WHITE ? "White " : "Black ") << pieceToChar(p.type);
            if (ctx.editorPalette.armedFromBoardSquare.has_value()) out << " (from the board)";
            out << "\n";
        }
        if (!ctx.statusMessage.empty()) out << " " << ctx.statusMessage << "\n";
    }

    void renderAnalysisScreen(const AppContext& ctx, const Board& board, const BoardHighlights& hl, std::ostringstream& out) {
        out << " Chess by ax82l  |  Analysis\n\n";
        std::vector<std::string> panel;
        std::vector<std::string> labels = analysisActionLabels(ctx);
        for (size_t i = 0; i < labels.size(); i++) {
            bool selected = ctx.analysisMenuFocused && ctx.analysisList.index == static_cast<int>(i);
            panel.push_back(panelItem(labels[i], ctx.analysisMenuFocused, selected));
        }
        if (!ctx.analysisHistory.empty()) {
            panel.push_back("");
            panel.push_back("Ply " + std::to_string(ctx.analysisHistory.size()) + ": " + ctx.analysisHistory.back().san);
        }
        if (!ctx.analysisInfoLines.empty()) {
            panel.push_back("");
            for (const auto& line : ctx.analysisInfoLines) panel.push_back(line);
        }
        DebugLayout dbg = layoutDebug(ctx, board, panel);
        drawBoardGrid(ctx, board, hl, out, panel, &dbg);
        appendDebugBelow(out, dbg);
        if (!ctx.statusMessage.empty()) out << " " << ctx.statusMessage << "\n";
    }

    void renderAnalysisSetup(const AppContext& ctx, std::ostringstream& out) {
        std::vector<std::string> labels = {"Start position", "Load FEN", "Load SAN moves", "Exit"};
        out << " Analysis\n\n";
        for (size_t i = 0; i < labels.size(); i++) {
            bool selected = (static_cast<int>(i) == ctx.menu.analysisSetupList.index);
            out << menuItem(labels[i], selected) << "\n";
        }
    }

    void renderPuzzleSetup(const AppContext& ctx, std::ostringstream& out) {
        out << " Puzzles\n\n";
        for (const std::string& line : puzzleSetupHeader(ctx)) out << " " << line << "\n";
        out << "\n";
        std::vector<std::string> labels = puzzleSetupLabels(ctx);
        if (labels.size() > 3) labels[3] = "Generate in background: " + colorizeState(ctx.puzzle.profile.backgroundGeneration);
        for (size_t i = 0; i < labels.size(); i++) {
            bool selected = (static_cast<int>(i) == ctx.puzzle.setupList.index);
            out << menuItem(labels[i], selected) << "\n";
        }
        out << "\n Left/Right: change    Enter: select\n";
        if (ctx.puzzle.setupList.index == 3) {
            out << "\n";
            for (const std::string& line : puzzleGeneratorLines(ctx)) out << " " << line << "\n";
        }
    }

    void renderPuzzleScreen(const AppContext& ctx, const Board& board, const BoardHighlights& hl, std::ostringstream& out) {
        out << " Chess by ax82l  |  Puzzles\n\n";
        std::vector<std::string> panel;
        std::vector<std::string> labels = puzzleActionLabels(ctx);
        for (size_t i = 0; i < labels.size(); i++) {
            bool selected = ctx.puzzle.actionFocused && ctx.puzzle.actionList.index == static_cast<int>(i);
            panel.push_back(panelItem(labels[i], ctx.puzzle.actionFocused, selected));
        }
        DebugLayout dbg = layoutDebug(ctx, board, panel);
        drawBoardGrid(ctx, board, hl, out, panel, &dbg);
        appendDebugBelow(out, dbg);
        if (ctx.puzzle.session.active() && ctx.puzzle.priorStatus != puzzle::PriorResult::None) {
            bool solvedBefore = ctx.puzzle.priorStatus == puzzle::PriorResult::Solved;
            out << " " << (solvedBefore ? FG_GREEN : FG_RED) << BOLD << (solvedBefore ? "Solved" : "Failed") << RESET << "\n";
        }
        for (const std::string& line : puzzleInfoLines(ctx)) out << " " << line << "\n";
        if (!ctx.statusMessage.empty()) out << "\n " << ctx.statusMessage << "\n";
    }

    std::vector<std::string> timeControlLabels(const AppContext& ctx) {
        const TimeControlConfig& config = ctx.timeControl;
        std::vector<std::string> labels;
        std::string whitePrefix = config.sameForBoth ? "" : "White ";
        std::string blackPrefix = "Black ";
        for (TimeControlRow row : timeControlRows(config)) {
            switch (row) {
                case TimeControlRow::Clock:
                    labels.push_back(std::string("Clock: ") + (config.timed ? "Timed" : "Unlimited"));
                    break;
                case TimeControlRow::Sides:
                    labels.push_back(std::string("Time for: ") + (config.sameForBoth ? "Both sides the same" : "White and Black separately"));
                    break;
                case TimeControlRow::WhitePreset:
                    labels.push_back((config.sameForBoth ? "Time: " : "White: ") + config.white.label());
                    break;
                case TimeControlRow::WhiteMinutes:
                    labels.push_back("  " + whitePrefix + "Minutes: " + withThousands(config.white.customMinutes));
                    break;
                case TimeControlRow::WhiteIncrement:
                    labels.push_back("  " + whitePrefix + "Increment: " + withThousands(config.white.customIncrementSec) + " s");
                    break;
                case TimeControlRow::BlackPreset:
                    labels.push_back("Black: " + config.black.label());
                    break;
                case TimeControlRow::BlackMinutes:
                    labels.push_back("  " + blackPrefix + "Minutes: " + withThousands(config.black.customMinutes));
                    break;
                case TimeControlRow::BlackIncrement:
                    labels.push_back("  " + blackPrefix + "Increment: " + withThousands(config.black.customIncrementSec) + " s");
                    break;
                case TimeControlRow::Exit:
                    labels.push_back("Exit");
                    break;
            }
        }
        return labels;
    }

    void renderTimeControlScreen(const AppContext& ctx, std::ostringstream& out) {
        std::vector<std::string> labels = timeControlLabels(ctx);
        out << " Time Control\n\n";
        out << " Left/Right: change    Enter: type an exact value (Custom)\n\n";
        for (size_t i = 0; i < labels.size(); i++) {
            bool selected = (static_cast<int>(i) == ctx.menu.timeControlList.index);
            out << menuItem(labels[i], selected) << "\n";
        }
        if (ctx.timeControl.timed) {
            out << "\n Presets: ";
            const auto& presets = timePresets();
            for (size_t i = 0; i < presets.size(); i++) {
                if (i) out << ", ";
                out << presets[i].minutes << "+" << presets[i].incrementSec;
            }
            out << "  (minutes + seconds per move)\n";
        }
    }
}

void initScreen() { std::cout << ENTER_ALT_SCREEN << HIDE_CURSOR << std::flush; }
void shutdownScreen() { std::cout << SHOW_CURSOR << LEAVE_ALT_SCREEN << std::flush; }

void renderFrame(const AppContext& ctx, const Board& board, const BoardHighlights& hl) {
    std::ostringstream out;
    out << CURSOR_HOME << CLEAR_TO_END;

    if (ctx.confirm.active()) {
        renderConfirm(ctx, out);
    } else if (ctx.settingsOpen) {
        renderSettingsScreen(ctx, out);
        if (!ctx.statusMessage.empty()) out << " " << ctx.statusMessage << "\n";
    } else if (ctx.state == AppState::MainMenu) {
        switch (ctx.menu.subScreen) {
            case MenuSubScreen::None:       renderMainMenuRoot(ctx, out); break;
            case MenuSubScreen::ModeSelect: renderModeSelect(ctx, out); break;
            case MenuSubScreen::Theme:      renderThemeScreen(ctx, out); break;
            case MenuSubScreen::GameRules:  renderGameRulesScreen(ctx, out); break;
            case MenuSubScreen::TimeControl: renderTimeControlScreen(ctx, out); break;
            case MenuSubScreen::Help:       renderTextPage(ctx, content::helpLines(), out); break;
            case MenuSubScreen::About:      renderAboutScreen(ctx, out); break;
            case MenuSubScreen::AnalysisSetup: renderAnalysisSetup(ctx, out); break;
            case MenuSubScreen::PuzzleSetup: renderPuzzleSetup(ctx, out); break;
            case MenuSubScreen::PuzzleStats: renderTextPage(ctx, puzzleStatsPage(ctx), out); break;
            case MenuSubScreen::License:    renderTextPage(ctx, content::loadLicenseLines(ctx.engineManager.exeDirectory()), out); break;
        }
        if (!ctx.statusMessage.empty() && ctx.menu.subScreen != MenuSubScreen::Help && ctx.menu.subScreen != MenuSubScreen::About
            && ctx.menu.subScreen != MenuSubScreen::License && ctx.menu.subScreen != MenuSubScreen::PuzzleStats) {
            out << " " << ctx.statusMessage << "\n";
        }
    } else if (ctx.state == AppState::InGame) {
        renderGameScreen(ctx, board, hl, out);
    } else if (ctx.state == AppState::InEditor) {
        renderEditorScreen(ctx, board, hl, out);
    } else if (ctx.state == AppState::InPuzzle) {
        renderPuzzleScreen(ctx, board, hl, out);
    } else {
        renderAnalysisScreen(ctx, board, hl, out);
    }

    bool boardScreen = !ctx.confirm.active() && !ctx.settingsOpen
                       && (ctx.state == AppState::InGame || ctx.state == AppState::InEditor
                           || ctx.state == AppState::InAnalysis || ctx.state == AppState::InPuzzle);
    if (ctx.debug.panel && !boardScreen && !ctx.confirm.active()) {
        out << "\n " << DIM << debug::footerLine(ctx, terminalColumns()) << RESET << "\n";
    }
    if (ctx.promotion.active && !ctx.confirm.active()) renderPromotionPicker(ctx, out);
    if (!ctx.confirm.active()) renderChatPromptSuffix(ctx, out);
    std::string frame = out.str();
    if (frameValid_ && frame == lastFrame_) return;
    std::cout << frame << std::flush;
    lastFrame_ = std::move(frame);
    frameValid_ = true;
}

void invalidateFrame() { frameValid_ = false; }

}
