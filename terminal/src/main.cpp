// main.cpp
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
#include <algorithm>
#include <cctype>
#include <csignal>
#include <iostream>
#include <optional>
#include <string>
#include "app_context.hpp"
#include "command.hpp"
#include "content_text.hpp"
#include "notation.hpp"
#include "settings_persistence.hpp"
#include "terminal_input.hpp"
#include "terminal_ui.hpp"
#include "logger.hpp"

#include "game_actions.hpp"
#include "menu_ui.hpp"
#include "settings_overlay.hpp"
#include "game_screen.hpp"
#include "analysis.hpp"
#include "theme_preview.hpp"
#include "puzzle_ui.hpp"

using namespace chess;
using chess::input::Key;
using chess::input::KeyPress;

namespace {

struct ScreenGuard {
    ScreenGuard() { ui::initScreen(); }
    ~ScreenGuard() { ui::shutdownScreen(); }
};

struct CliOptions {
    bool debug = false;
    bool help = false;
    std::optional<log::Level> level;
    std::string logFile;
    std::string error;
};

const char* kUsage =
    "Usage: chess_tui [options]\n"
    "  --debug              developer mode: technical side panel and a debug log (level info)\n"
    "  --log-level=LEVEL    off, error, warn, info, debug or trace\n"
    "  --log-file=PATH      write the log to PATH instead of ~/.chess_by_ax82l_debug.log\n"
    "                       (only used while logging is on: add --debug or --log-level)\n"
    "  -h, --help           show this text\n"
    "Inside the program: /debug, /loglevel and /log do the same without restarting.\n";

CliOptions parseArgs(int argc, char** argv) {
    CliOptions cli;
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        auto valueOf = [&](const std::string& name, std::string& out) -> bool {
            if (arg == name) {
                if (i + 1 >= argc) { cli.error = name + " needs a value."; return true; }
                out = argv[++i];
                return true;
            }
            if (arg.rfind(name + "=", 0) == 0) { out = arg.substr(name.size() + 1); return true; }
            return false;
        };
        std::string value;
        if (arg == "--debug") cli.debug = true;
        else if (arg == "-h" || arg == "--help") cli.help = true;
        else if (valueOf("--log-level", value)) {
            if (!cli.error.empty()) return cli;
            auto level = log::parseLevel(value);
            if (!level) { cli.error = "Unknown log level '" + value + "'."; return cli; }
            cli.level = *level;
        } else if (valueOf("--log-file", value)) {
            if (!cli.error.empty()) return cli;
            if (value.empty()) { cli.error = "--log-file needs a path."; return cli; }
            cli.logFile = value;
        } else {
            cli.error = "Unknown option '" + arg + "'.";
            return cli;
        }
    }
    return cli;
}

std::string autoStatusLine(const AppContext& ctx, const Board& board, bool inCheck) {
    if (ctx.state != AppState::InGame) return "";
    if (ctx.result != GameResult::ONGOING) {
        std::string line;
        switch (ctx.result) {
            case GameResult::WHITE_WINS: line = "White wins"; break;
            case GameResult::BLACK_WINS: line = "Black wins"; break;
            case GameResult::DRAW: line = "Draw"; break;
            default: break;
        }
        if (ctx.resultReason == "time") line += " on time";
        else if (!ctx.resultReason.empty()) line += " (" + ctx.resultReason + ")";
        return line;
    }
    std::string side = (board.sideToMove() == Color::WHITE) ? "White" : "Black";
    return inCheck ? ("Check, " + side + " to move") : (side + " to move");
}

struct LegalMoveCache {
    uint64_t revision = 0;
    bool valid = false;
    std::vector<Move> moves;
};

const std::vector<Move>& cachedLegalMoves(LegalMoveCache& cache, const Board& board, bool annotate) {
    if (!cache.valid || cache.revision != board.revision()) {
        cache.moves = board.generateLegalMoves();
        if (annotate) annotateCheckFlags(board, cache.moves);
        cache.revision = board.revision();
        cache.valid = true;
    }
    return cache.moves;
}

std::string processTypedLine(AppContext& ctx, CommandRouter& router, const std::vector<Move>& legalMoves,
                              const std::string& typed) {
    CommandOutcome outcome;
    if (router.tryHandle(typed, ctx, outcome)) return outcome.message;
    if (ctx.state == AppState::InPuzzle && !typed.empty()) return submitPuzzleTyped(ctx, typed);
    if (ctx.state == AppState::InGame && ctx.result == GameResult::ONGOING && !typed.empty()) {
        std::string lockReason = boardLockReason(ctx);
        if (!lockReason.empty()) return lockReason;
        auto matched = parseUserMove(typed, legalMoves, ctx.board);
        if (matched) {
            commitMove(ctx, *matched, legalMoves);
            ctx.selectedSquare.reset();
            return "";
        }
        return "Illegal move";
    }
    return "";
}

}

int main(int argc, char** argv) {
    log::Logger& logger = log::Logger::instance();
    CliOptions cli = parseArgs(argc, argv);
    if (cli.help) { std::cout << kUsage; return 0; }
    if (!cli.error.empty()) { std::cerr << cli.error << "\n" << kUsage; return 2; }

    std::signal(SIGPIPE, SIG_IGN);
    input::installTerminalRestoreHandlers();
    AppContext ctx;
    CommandRouter router;
    loadSettings(ctx.settings);

    DebugSettings savedDebug;
    loadDebugSettings(savedDebug);
    ctx.debug.panel = savedDebug.panel;
    log::Level startLevel = savedDebug.level;
    if (cli.debug) {
        ctx.debug.panel = true;
        if (!cli.level && static_cast<int>(startLevel) < static_cast<int>(log::Level::Info)) startLevel = log::Level::Info;
    }
    if (cli.level) startLevel = *cli.level;
    logger.setPreferredPath(cli.logFile);
    bool logFileOk = logger.configure(startLevel, logger.preferredPath());
    LOG_INFO("app", "started, version " << content::versionString() << ", log level " << log::levelName(startLevel)
                    << (cli.debug ? ", --debug" : "") << (logFileOk ? "" : ", log file could not be opened"));
    ctx.engineManager.init(argc > 0 ? argv[0] : "");
    puzzle::loadPuzzleData(ctx.puzzle, ctx.engineManager.exeDirectory());
    puzzle::refreshWorker(ctx.puzzle);

    {
    ScreenGuard screenGuard;
    input::RawModeGuard rawGuard;

    bool needRedraw = true;
    LegalMoveCache gameMoveCache;
    LegalMoveCache analysisMoveCache;
    std::string stickyStatus;
    std::chrono::steady_clock::time_point stickyUntil;
    while (!ctx.quitRequested) {
        std::vector<Move> legalMoves;
        std::vector<Move> analysisLegalMoves;
        const Board& activeBoard = (ctx.state == AppState::InEditor) ? ctx.editorBoard
                            : (ctx.state == AppState::InAnalysis) ? ctx.analysisBoard
                            : (ctx.state == AppState::InPuzzle) ? ctx.puzzle.session.board()
                            : ctx.board;
        ui::BoardHighlights highlights;
        bool inCheck = false;

        if (ctx.state == AppState::InGame && ctx.currentGameMode == GameMode::PvP && ctx.autoFlipForMover
            && ctx.result == GameResult::ONGOING) {
            ctx.whiteAtBottom = (ctx.board.sideToMove() == Color::WHITE);
        }

        updateClock(ctx);
        if (ctx.state == AppState::InGame) refreshGameResult(ctx);
        pumpEngineTurn(ctx);
        pumpPendingSearch(ctx);
        if (ctx.state == AppState::InGame) refreshGameResult(ctx);
        if (ctx.state == AppState::InGame && ctx.currentGameMode == GameMode::EvE) ctx.gameMenu.focused = true;
        updatePuzzles(ctx);

        if (ctx.hintFrom.has_value() && std::chrono::steady_clock::now() >= ctx.hintExpiresAt) {
            ctx.hintFrom.reset();
            ctx.hintTo.reset();
        }

        if (ctx.state == AppState::InGame && ctx.result == GameResult::ONGOING) {
            legalMoves = cachedLegalMoves(gameMoveCache, ctx.board, true);

            if (!ctx.history.empty()) {
                highlights.lastMoveFrom = ctx.history.back().move.from;
                highlights.lastMoveTo = ctx.history.back().move.to;
            }
            inCheck = ctx.board.isInCheck(ctx.board.sideToMove());
            if (inCheck) highlights.checkSquare = ctx.board.kingSquare(ctx.board.sideToMove());
            highlights.hintFrom = ctx.hintFrom;
            highlights.hintTo = ctx.hintTo;

            if (ctx.selectedSquare.has_value()) {
                if (ctx.rules.showLegalMoves) {
                    for (const Move& m : legalMoves) if (m.from == *ctx.selectedSquare) highlights.legalDestinations.push_back(m.to);
                }
            } else if (ctx.rules.showAllLegalMoves) {
                for (const Move& m : legalMoves) highlights.legalDestinations.push_back(m.to);
            }
            if (!ctx.gameMenu.focused) highlights.cursorSquare = ctx.cursorSquare;
            highlights.selectedSquare = ctx.selectedSquare;
        } else if (ctx.state == AppState::InEditor) {
            if (!ctx.editorPalette.focused) highlights.cursorSquare = ctx.cursorSquare;
        } else if (ctx.state == AppState::InAnalysis) {
            analysisLegalMoves = cachedLegalMoves(analysisMoveCache, ctx.analysisBoard, false);

            if (!ctx.analysisHistory.empty()) {
                highlights.lastMoveFrom = ctx.analysisHistory.back().move.from;
                highlights.lastMoveTo = ctx.analysisHistory.back().move.to;
            }
            if (ctx.analysisBoard.isInCheck(ctx.analysisBoard.sideToMove())) {
                highlights.checkSquare = ctx.analysisBoard.kingSquare(ctx.analysisBoard.sideToMove());
            }
            highlights.hintFrom = ctx.analysisHintFrom;
            highlights.hintTo = ctx.analysisHintTo;
            if (!ctx.analysisMenuFocused) highlights.cursorSquare = ctx.cursorSquare;

            if (ctx.selectedSquare.has_value()) {
                if (ctx.rules.showLegalMoves) {
                    for (const Move& m : analysisLegalMoves) if (m.from == *ctx.selectedSquare) highlights.legalDestinations.push_back(m.to);
                }
            } else if (ctx.rules.showAllLegalMoves) {
                for (const Move& m : analysisLegalMoves) highlights.legalDestinations.push_back(m.to);
            }
            highlights.selectedSquare = ctx.selectedSquare;
        }

        if (ctx.state == AppState::InPuzzle && ctx.puzzle.session.active()) {
            puzzle::PuzzleSession& ps = ctx.puzzle.session;
            if (ps.lastFrom() != NO_SQUARE) {
                highlights.lastMoveFrom = ps.lastFrom();
                highlights.lastMoveTo = ps.lastTo();
            }
            const Board& pb = ps.board();
            if (pb.isInCheck(pb.sideToMove())) highlights.checkSquare = pb.kingSquare(pb.sideToMove());
            highlights.hintFrom = ps.hintFrom();
            highlights.hintTo = ps.hintTo();
            if (ps.solverToMove()) {
                const std::vector<Move>& pl = ps.legalMoves();
                if (ctx.selectedSquare.has_value()) {
                    if (ctx.rules.showLegalMoves) {
                        for (const Move& m : pl) if (m.from == *ctx.selectedSquare) highlights.legalDestinations.push_back(m.to);
                    }
                }
            }
            if (!ctx.puzzle.actionFocused) highlights.cursorSquare = ctx.cursorSquare;
            highlights.selectedSquare = ctx.selectedSquare;
        }

        bool inThemeScreen = (ctx.state == AppState::MainMenu && ctx.menu.subScreen == MenuSubScreen::Theme
                              && !ctx.menu.themeEditingField);
        if (inThemeScreen) tickThemePreview(ctx.menu.themePreview);

        {
            auto now = std::chrono::steady_clock::now();
            if (!ctx.statusMessage.empty()) {
                stickyStatus = ctx.statusMessage;
                stickyUntil = now + std::chrono::seconds(4);
            } else if (needRedraw) {
                stickyStatus.clear();
            } else if (!stickyStatus.empty() && now < stickyUntil) {
                ctx.statusMessage = stickyStatus;
            } else {
                stickyStatus.clear();
            }
        }

        std::string savedStatus = ctx.statusMessage;
        if (savedStatus.empty()) savedStatus = autoStatusLine(ctx, ctx.board, inCheck);
        ctx.statusMessage = savedStatus;
        if (needRedraw) { ui::invalidateFrame(); needRedraw = false; }
        ui::renderFrame(ctx, activeBoard, highlights);
        ctx.statusMessage.clear();

        bool engineTurnActive = false;
        if (ctx.state == AppState::InGame && ctx.currentGameMode != GameMode::PvP
            && ctx.result == GameResult::ONGOING) {
            Color mover = ctx.board.sideToMove();
            engineTurnActive = (mover == Color::WHITE) ? (ctx.gameEngineWhite != nullptr)
                                                        : (ctx.gameEngineBlack != nullptr);
        }
        bool hintActive = ctx.hintFrom.has_value() || ctx.pending.active();
        bool clockActive = ctx.state == AppState::InGame && ctx.result == GameResult::ONGOING
                           && ctx.clock.enabled() && ctx.clock.running();
        bool puzzleBusy = ctx.state == AppState::InPuzzle && ctx.puzzle.session.active()
                          && (ctx.puzzle.session.waiting() || ctx.puzzle.session.phase() == puzzle::PuzzlePhase::Solving);
        bool puzzleBackground = ctx.puzzle.worker.running() || ctx.puzzle.awaitingPuzzle;
        int pollMs = (inThemeScreen || engineTurnActive || hintActive || (puzzleBusy && ctx.puzzle.session.waiting())) ? 30
                   : (clockActive ? 50 : (puzzleBusy ? 500 : (puzzleBackground ? 700 : -1)));
        KeyPress kp = input::readKey(pollMs, ctx.chatOpen);
        if (kp.key == Key::Timeout) continue;
        if (kp.key == Key::None) { ctx.quitRequested = true; break; }
        needRedraw = true;
        if (kp.key == Key::Resize) continue;

        if (ctx.chatOpen) {
            if (kp.key == Key::Escape || kp.key == Key::CtrlC) {
                ctx.chatOpen = false;
                ctx.chatBuffer.clear();
            } else if (kp.key == Key::Enter) {
                std::string typed = ctx.chatBuffer;
                ctx.chatBuffer.clear();
                if (!typed.empty()) ctx.statusMessage = processTypedLine(ctx, router, legalMoves, typed);
            } else if (kp.key == Key::Char) {
                if (kp.ch == 0x7F || kp.ch == 0x08) {
                    if (!ctx.chatBuffer.empty()) ctx.chatBuffer.pop_back();
                } else if (std::isprint(static_cast<unsigned char>(kp.ch))) {
                    ctx.chatBuffer += kp.ch;
                }
            }
            continue;
        }

        if (ctx.promotion.active) {
            bool stale = ctx.promotion.inPuzzle ? (ctx.state != AppState::InPuzzle || !ctx.puzzle.session.solverToMove())
                       : ctx.promotion.inAnalysis ? ctx.state != AppState::InAnalysis
                                                   : (ctx.state != AppState::InGame || ctx.result != GameResult::ONGOING);
            if (stale) { ctx.promotion = PromotionPicker{}; ctx.selectedSquare.reset(); }
            else if (ctx.promotion.inPuzzle) { handlePuzzlePromotionKey(ctx, kp); continue; }
            else { handlePromotionKey(ctx, kp, legalMoves, analysisLegalMoves); continue; }
        }
        if (ctx.pending.active() && (kp.key == Key::Escape || kp.key == Key::CtrlC)) {
            cancelPendingSearch(ctx, "Search cancelled.");
            continue;
        }
        if (ctx.confirm.active()) { handleConfirmKey(ctx, kp); continue; }
        if (kp.key == Key::OpenCommandLine) { ctx.chatOpen = true; continue; }
        if (kp.key == Key::CtrlC) {
            if (ctx.selectedSquare.has_value()) ctx.selectedSquare.reset();
            else if (ctx.settingsOpen) ctx.settingsOpen = false;
            else if (ctx.gameMenu.focused) ctx.gameMenu.focused = false;
            else if (ctx.state == AppState::InPuzzle && ctx.puzzle.actionFocused && !ctx.puzzle.session.finished()) ctx.puzzle.actionFocused = false;
            else if (ctx.editorPalette.focused) ctx.editorPalette.focused = false;
            else if (ctx.menu.subScreen == MenuSubScreen::PuzzleStats) ctx.menu.subScreen = MenuSubScreen::PuzzleSetup;
            else if (ctx.menu.subScreen != MenuSubScreen::None) ctx.menu.subScreen = MenuSubScreen::None;
            continue;
        }
        if (ctx.settingsOpen) { handleSettingsKey(ctx, kp); continue; }

        if (ctx.state == AppState::MainMenu) {
            switch (ctx.menu.subScreen) {
                case MenuSubScreen::None:       handleMenuRootKey(ctx, router, kp); break;
                case MenuSubScreen::ModeSelect: handleModeSelectKey(ctx, router, kp); break;
                case MenuSubScreen::Theme:
                    if (kp.key == Key::Enter && ctx.menu.themeList.index >= 0 && ctx.menu.themeList.index <= 3) {
                        handleThemeFieldEdit(ctx);
                    } else {
                        handleThemeKey(ctx, kp);
                    }
                    break;
                case MenuSubScreen::GameRules:  handleGameRulesKey(ctx, kp); break;
                case MenuSubScreen::TimeControl: handleTimeControlKey(ctx, kp); break;
                case MenuSubScreen::Help:       handleTextPageKey(ctx, kp, content::helpLines().size()); break;
                case MenuSubScreen::About:      handleAboutKey(ctx, kp); break;
                case MenuSubScreen::AnalysisSetup: handleAnalysisSetupKey(ctx, router, kp); break;
                case MenuSubScreen::PuzzleSetup: handlePuzzleSetupKey(ctx, kp); break;
                case MenuSubScreen::PuzzleStats: handlePuzzleStatsKey(ctx, kp); break;
                case MenuSubScreen::License:    handleLicenseKey(ctx, kp, content::loadLicenseLines(ctx.engineManager.exeDirectory()).size()); break;
            }
            continue;
        }

        if (ctx.state == AppState::InGame) {
            handleGameKey(ctx, router, kp, legalMoves);
            continue;
        }
        if (ctx.state == AppState::InEditor) {
            if (ctx.editorCastling.active) {
                handleEditorCastlingKey(ctx, kp);
            } else {
                handleEditorKey(ctx, router, kp);
            }
            continue;
        }
        if (ctx.state == AppState::InAnalysis) {
            handleAnalysisKey(ctx, router, kp, analysisLegalMoves);
            continue;
        }
        if (ctx.state == AppState::InPuzzle) {
            handlePuzzleKey(ctx, kp);
            continue;
        }
    }

    LOG_INFO("app", "shutting down");
    ctx.puzzle.worker.stop();
    if (ctx.puzzle.loaded) puzzle::savePuzzleData(ctx.puzzle);
    }

    if (ctx.quitRequested) std::cout << "\nGoodbye!\n";
    return 0;
}
