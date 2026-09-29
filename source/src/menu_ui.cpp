#include "menu_ui.hpp"
#include "settings_overlay.hpp"
#include "ui_prompts.hpp"
#include "settings_persistence.hpp"
#include "color_theme.hpp"
#include "content_text.hpp"
#include "game_actions.hpp"
#include <algorithm>

namespace chess {

using input::Key;
using input::KeyPress;

void handleMenuRootKey(AppContext& ctx, CommandRouter& router, const KeyPress& kp) {
    static constexpr MainMenuItem kItems[] = {
        MainMenuItem::NewGame, MainMenuItem::Analysis, MainMenuItem::Theme,
        MainMenuItem::Settings, MainMenuItem::Help, MainMenuItem::About, MainMenuItem::Exit
    };
    constexpr int n = 7;
    int idx = 0;
    for (int i = 0; i < n; i++) if (kItems[i] == ctx.menu.rootSelection) idx = i;

    if (kp.key == Key::Up)   { ctx.menu.rootSelection = kItems[(idx - 1 + n) % n]; return; }
    if (kp.key == Key::Down) { ctx.menu.rootSelection = kItems[(idx + 1) % n]; return; }
    if (kp.key != Key::Enter) return;

    CommandOutcome outcome;
    switch (ctx.menu.rootSelection) {
        case MainMenuItem::NewGame:
            ctx.menu.subScreen = MenuSubScreen::ModeSelect;
            ctx.menu.modeSelection = GameMode::PvP;
            ctx.menu.modeBarIndex = -1;
            break;
        case MainMenuItem::Analysis:
            ctx.menu.subScreen = MenuSubScreen::AnalysisSetup;
            ctx.menu.analysisSetupList.index = 0;
            break;
        case MainMenuItem::Theme:
            ctx.menu.subScreen = MenuSubScreen::Theme;
            ctx.menu.themeList.index = 0;
            ctx.menu.themeEditingField = false;
            ctx.menu.themePreview.reset();
            break;
        case MainMenuItem::Settings:
            router.tryHandle("/s", ctx, outcome);
            ctx.statusMessage = outcome.message;
            break;
        case MainMenuItem::Help:
            ctx.menu.subScreen = MenuSubScreen::Help;
            ctx.menu.textAtExit = false;
            ctx.menu.textScrollTop = 0;
            break;
        case MainMenuItem::About:
            ctx.menu.subScreen = MenuSubScreen::About;
            ctx.menu.textAtExit = false;
            ctx.menu.textScrollTop = 0;
            break;
        case MainMenuItem::Exit:
            router.tryHandle("/exit", ctx, outcome);
            ctx.statusMessage = outcome.message;
            break;
    }
}

void handleModeSelectKey(AppContext& ctx, CommandRouter& router, const KeyPress& kp) {
    if (kp.key == Key::Escape) { ctx.menu.subScreen = MenuSubScreen::None; return; }
    CommandOutcome outcome;

    if (ctx.menu.modeBarIndex < 0) {
        if (kp.key == Key::Left || kp.key == Key::Right) {
            int m = static_cast<int>(ctx.menu.modeSelection);
            m = (kp.key == Key::Right) ? (m + 1) % 3 : (m + 2) % 3;
            ctx.menu.modeSelection = static_cast<GameMode>(m);
            return;
        }
        if (kp.key == Key::Down) { ctx.menu.modeBarIndex = 0; return; }
        if (kp.key == Key::Enter) {
            if (ctx.menu.modeSelection == GameMode::PvP) {
                router.tryHandle("/n", ctx, outcome);
                ctx.currentGameMode = GameMode::PvP;
                ctx.statusMessage = outcome.message;
                ctx.menu.subScreen = MenuSubScreen::None;
            } else {
                startEngineGame(ctx, router, ctx.menu.modeSelection);
            }
        }
        return;
    }

    std::vector<std::string> items = {"Play", "Game rules", "Edit board"};
    if (ctx.menu.modeSelection == GameMode::PvP) items.push_back("Flip board");
    if (ctx.menu.modeSelection == GameMode::PvE) { items.push_back("Choose engine"); items.push_back("Play as"); }
    if (ctx.menu.modeSelection == GameMode::EvE) { items.push_back("White engine"); items.push_back("Black engine"); }
    items.push_back("Exit");

    if (kp.key == Key::Up) {
        if (ctx.menu.modeBarIndex <= 0) { ctx.menu.modeBarIndex = -1; return; }
        ctx.menu.modeBarIndex--;
        return;
    }
    if (kp.key == Key::Down) {
        int n = static_cast<int>(items.size());
        ctx.menu.modeBarIndex = std::min(ctx.menu.modeBarIndex + 1, n - 1);
        return;
    }
    if (kp.key != Key::Enter) return;

    const std::string& item = items[ctx.menu.modeBarIndex];
    if (item == "Play") {
        if (ctx.menu.modeSelection == GameMode::PvP) {
            router.tryHandle("/n", ctx, outcome);
            ctx.currentGameMode = GameMode::PvP;
            ctx.statusMessage = outcome.message;
            ctx.menu.subScreen = MenuSubScreen::None;
        } else {
            startEngineGame(ctx, router, ctx.menu.modeSelection);
        }
    } else if (item == "Game rules") {
        ctx.menu.subScreen = MenuSubScreen::GameRules;
        ctx.menu.gameRulesList.index = 0;
    } else if (item == "Edit board") {
        ctx.whiteAtBottom = true;
        ctx.editorPalette = EditorPalette{};
        ctx.state = AppState::InEditor;
        ctx.menu.subScreen = MenuSubScreen::None;
        ctx.statusMessage = "Editor opened.";
    } else if (item == "Flip board") {
        ctx.autoFlipForMover = !ctx.autoFlipForMover;
        ctx.statusMessage = std::string("Flip board: ") + (ctx.autoFlipForMover ? "on" : "off");
    } else if (item == "Choose engine") {
        openEnginePicker(ctx, EngineSettingsOverlay::PickTarget::PveOpponent);
    } else if (item == "White engine") {
        openEnginePicker(ctx, EngineSettingsOverlay::PickTarget::EveWhite);
    } else if (item == "Black engine") {
        openEnginePicker(ctx, EngineSettingsOverlay::PickTarget::EveBlack);
    } else if (item == "Play as") {
        ctx.pveHumanIsWhite = !ctx.pveHumanIsWhite;
        ctx.statusMessage = std::string("Playing as ") + (ctx.pveHumanIsWhite ? "White" : "Black") + ".";
    } else if (item == "Exit") {
        ctx.menu.subScreen = MenuSubScreen::None;
    }
}

void handleThemeKey(AppContext& ctx, const KeyPress& kp) {
    if (kp.key == Key::Escape) { ctx.menu.subScreen = MenuSubScreen::None; return; }
    if (kp.key == Key::Up)   { ctx.menu.themeList.move(-1, 7); return; }
    if (kp.key == Key::Down) { ctx.menu.themeList.move(1, 7); return; }
    if (kp.key != Key::Enter) return;

    ui::Theme& theme = ctx.settings.theme;
    switch (ctx.menu.themeList.index) {
        case 4: {
            theme.pieceShape = (theme.pieceShape == ui::PieceShape::Normal) ? ui::PieceShape::Letter
                              : (theme.pieceShape == ui::PieceShape::Letter) ? ui::PieceShape::Blindfold
                              : ui::PieceShape::Normal;
            saveSettings(ctx.settings);
            return;
        }
        case 5:
            theme.showCoordinates = !theme.showCoordinates;
            saveSettings(ctx.settings);
            return;
        case 6: ctx.menu.subScreen = MenuSubScreen::None; return;
        default: break;
    }
}

void handleThemeFieldEdit(AppContext& ctx) {
    static const char* fieldNames[] = {"Square (light)", "Square (dark)", "Piece (white)", "Piece (black)"};
    int idx = ctx.menu.themeList.index;
    if (idx < 0 || idx > 3) return;

    bool cancelled = false;
    std::string text = ui_prompts::promptLine(ctx, std::string(fieldNames[idx]) + " hex", cancelled);
    if (cancelled) return;
    if (!ui::isValidHex(text)) { ctx.statusMessage = "Not a valid hex color."; return; }

    ui::RGB value = ui::hexToRgb(text);
    ui::Theme& theme = ctx.settings.theme;
    switch (idx) {
        case 0: theme.lightSquare = value; ctx.statusMessage = "Square (light) updated."; break;
        case 1: theme.darkSquare = value; ctx.statusMessage = "Square (dark) updated."; break;
        case 2: {
            double threshold = ui::rgbToHsl(theme.pieceBoundary).l;
            bool adjusted = ui::rgbToHsl(value).l <= threshold;
            theme.whitePiecePreference = value;
            ctx.statusMessage = adjusted ? "Piece (white) updated (lightened to stay on its side of the boundary)."
                                          : "Piece (white) updated.";
            break;
        }
        case 3: {
            double threshold = ui::rgbToHsl(theme.pieceBoundary).l;
            bool adjusted = ui::rgbToHsl(value).l >= threshold;
            theme.blackPiecePreference = value;
            ctx.statusMessage = adjusted ? "Piece (black) updated (darkened to stay on its side of the boundary)."
                                          : "Piece (black) updated.";
            break;
        }
    }
    saveSettings(ctx.settings);
}

void handleGameRulesKey(AppContext& ctx, const KeyPress& kp) {
    std::vector<GameRuleRow> rows = gameRulesRows(ctx.menu.modeSelection);
    int itemCount = static_cast<int>(rows.size());

    if (kp.key == Key::Escape) { ctx.menu.subScreen = MenuSubScreen::ModeSelect; return; }
    if (kp.key == Key::Up)   { ctx.menu.gameRulesList.move(-1, itemCount); return; }
    if (kp.key == Key::Down) { ctx.menu.gameRulesList.move(1, itemCount); return; }
    if (kp.key != Key::Enter) return;

    int idx = ctx.menu.gameRulesList.index;
    if (idx < 0 || idx >= itemCount) return;

    switch (rows[idx]) {
        case GameRuleRow::ShowLegalMoves:    ctx.rules.showLegalMoves = !ctx.rules.showLegalMoves; break;
        case GameRuleRow::ShowAllLegalMoves: ctx.rules.showAllLegalMoves = !ctx.rules.showAllLegalMoves; break;
        case GameRuleRow::FiftyMove:         ctx.rules.fiftyMoveRule = !ctx.rules.fiftyMoveRule; break;
        case GameRuleRow::Threefold:         ctx.rules.threefoldRepetition = !ctx.rules.threefoldRepetition; break;
        case GameRuleRow::Hints:             ctx.rules.hintsEnabled = !ctx.rules.hintsEnabled; break;
        case GameRuleRow::UndoRedo:          ctx.rules.undoRedoEnabled = !ctx.rules.undoRedoEnabled; break;
        case GameRuleRow::Save:
            ctx.statusMessage = saveGameRules(ctx.rules) ? "Game rules saved." : "Couldn't save game rules (no writable HOME?).";
            break;
        case GameRuleRow::Load:
            ctx.statusMessage = loadGameRules(ctx.rules) ? "Game rules loaded." : "No saved game rules found.";
            break;
        case GameRuleRow::Exit:
            ctx.menu.subScreen = MenuSubScreen::ModeSelect;
            break;
    }
}

void handleTextPageKey(AppContext& ctx, const KeyPress& kp, size_t lineCount) {
    constexpr int viewport = 14;
    int maxScroll = std::max(0, static_cast<int>(lineCount) - viewport);

    if (kp.key == Key::Escape) {
        ctx.menu.subScreen = MenuSubScreen::None;
        return;
    }
    if (ctx.menu.textAtExit) {
        if (kp.key == Key::Down) ctx.menu.textAtExit = false;
        else if (kp.key == Key::Enter) ctx.menu.subScreen = MenuSubScreen::None;
        return;
    }
    if (kp.key == Key::Up) {
        if (ctx.menu.textScrollTop <= 0) ctx.menu.textAtExit = true;
        else ctx.menu.textScrollTop--;
    } else if (kp.key == Key::Down) {
        ctx.menu.textScrollTop = std::min(ctx.menu.textScrollTop + 1, maxScroll);
    }
}

void handleAboutKey(AppContext& ctx, const KeyPress& kp) {
    constexpr int viewport = 14;
    int maxScroll = std::max(0, static_cast<int>(content::aboutLines().size()) - viewport);

    if (kp.key == Key::Escape) {
        ctx.menu.subScreen = MenuSubScreen::None;
        ctx.menu.aboutAtLicenseLink = false;
        return;
    }
    if (ctx.menu.textAtExit) {
        if (kp.key == Key::Down) ctx.menu.textAtExit = false;
        else if (kp.key == Key::Enter) { ctx.menu.subScreen = MenuSubScreen::None; ctx.menu.aboutAtLicenseLink = false; }
        return;
    }
    if (ctx.menu.aboutAtLicenseLink) {
        if (kp.key == Key::Up) ctx.menu.aboutAtLicenseLink = false;
        else if (kp.key == Key::Enter) {
            ctx.menu.subScreen = MenuSubScreen::License;
            ctx.menu.textScrollTop = 0;
            ctx.menu.textAtExit = false;
        }
        return;
    }
    if (kp.key == Key::Up) {
        if (ctx.menu.textScrollTop <= 0) ctx.menu.textAtExit = true;
        else ctx.menu.textScrollTop--;
    } else if (kp.key == Key::Down) {
        if (ctx.menu.textScrollTop >= maxScroll) ctx.menu.aboutAtLicenseLink = true;
        else ctx.menu.textScrollTop++;
    }
}

void handleLicenseKey(AppContext& ctx, const KeyPress& kp, size_t lineCount) {
    constexpr int viewport = 14;
    int maxScroll = std::max(0, static_cast<int>(lineCount) - viewport);

    if (kp.key == Key::Escape) { ctx.menu.subScreen = MenuSubScreen::About; return; }
    if (ctx.menu.textAtExit) {
        if (kp.key == Key::Down) ctx.menu.textAtExit = false;
        else if (kp.key == Key::Enter) ctx.menu.subScreen = MenuSubScreen::About;
        return;
    }
    if (kp.key == Key::Up) {
        if (ctx.menu.textScrollTop <= 0) ctx.menu.textAtExit = true;
        else ctx.menu.textScrollTop--;
    } else if (kp.key == Key::Down) {
        ctx.menu.textScrollTop = std::min(ctx.menu.textScrollTop + 1, maxScroll);
    }
}

void handleConfirmKey(AppContext& ctx, const KeyPress& kp) {
    bool resolve = false, yes = false;
    if (kp.key == Key::Up || kp.key == Key::Down || kp.key == Key::Left || kp.key == Key::Right) {
        ctx.confirm.index = 1 - ctx.confirm.index;
        return;
    }
    if (kp.key == Key::Enter) { resolve = true; yes = (ctx.confirm.index == 0); }
    else if (kp.key == Key::Char && (kp.ch == 'y' || kp.ch == 'Y')) { resolve = true; yes = true; }
    else if (kp.key == Key::Char && (kp.ch == 'n' || kp.ch == 'N')) { resolve = true; yes = false; }
    else if (kp.key == Key::Escape) { resolve = true; yes = false; }
    if (!resolve) return;

    ConfirmPurpose purpose = ctx.confirm.purpose;
    ctx.confirm = ConfirmDialog{};
    if (purpose == ConfirmPurpose::DrawOffer) {
        if (yes) { ctx.result = GameResult::DRAW; ctx.resultReason = "agreement"; }
        else ctx.statusMessage = "Draw declined.";
    } else if (purpose == ConfirmPurpose::ClearBoard) {
        if (yes) ctx.editorBoard.loadFEN("8/8/8/8/8/8/8/8 w - - 0 1");
    }
}

}
