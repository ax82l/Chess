// command.cpp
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
#include "command.hpp"
#include "logger.hpp"
#include <iomanip>
#include "color_theme.hpp"
#include "notation.hpp"
#include "settings_persistence.hpp"
#include "uci_engine.hpp"
#include "engine_slots.hpp"
#include "game_actions.hpp"
#include "analysis.hpp"
#include "puzzle_ui.hpp"
#include "settings_overlay.hpp"
#include <algorithm>
#include <chrono>
#include <sstream>

namespace chess {

namespace {
    std::string toLower(std::string s) {
        std::transform(s.begin(), s.end(), s.begin(), ::tolower);
        return s;
    }

    std::vector<std::string> tokenize(const std::string& s) {
        std::istringstream iss(s);
        std::vector<std::string> tokens;
        std::string tok;
        while (iss >> tok) tokens.push_back(tok);
        return tokens;
    }

    bool parseBool(const std::string& s, bool& out) {
        std::string v = toLower(s);
        if (v == "true" || v == "on" || v == "1" || v == "yes") { out = true; return true; }
        if (v == "false" || v == "off" || v == "0" || v == "no") { out = false; return true; }
        return false;
    }

    std::string joinFrom(const std::vector<std::string>& args, size_t startIdx) {
        std::ostringstream out;
        for (size_t i = startIdx; i < args.size(); i++) {
            if (i > startIdx) out << " ";
            out << args[i];
        }
        return out.str();
    }

    std::string formatHistory(const std::vector<HistoryEntry>& hist) {
        std::ostringstream out;
        for (size_t i = 0; i < hist.size(); i++) {
            if (i % 2 == 0) out << (i / 2 + 1) << ". ";
            out << hist[i].san << " ";
        }
        return out.str();
    }

    bool ensureActiveEngineSession(AppContext& ctx, std::string& error) {
        return ensureDefaultEngineSession(ctx, error);
    }

    CommandOutcome applyMoveSequence(Board& board, std::vector<HistoryEntry>& history,
                                      const std::vector<std::string>& tokens) {
        int applied = 0;
        for (const std::string& token : tokens) {
            std::vector<Move> legalMoves = board.generateLegalMoves();
            annotateCheckFlags(board, legalMoves);
            auto matched = parseUserMove(token, legalMoves, board);
            if (!matched) {
                std::ostringstream msg;
                msg << "Stopped at move " << (applied + 1) << " (\"" << token << "\"): not legal here. "
                    << applied << " move(s) applied.";
                return {applied > 0, msg.str()};
            }
            std::string san = moveToSAN(board, *matched, legalMoves);
            Color mover = board.sideToMove();
            UndoInfo undo;
            board.makeMove(*matched, undo);
            history.push_back(HistoryEntry{*matched, san, mover, undo, ClockSnapshot{}});
            applied++;
        }
        std::ostringstream msg;
        msg << "Applied " << applied << " move(s). FEN: " << board.toFEN();
        return {true, msg.str()};
    }
}

namespace {

void persistDebugSettings(const AppContext& ctx) {
    DebugSettings debug;
    debug.panel = ctx.debug.panel;
    debug.level = log::Logger::instance().level();
    saveDebugSettings(debug);
}

std::string logTargetText() {
    log::Logger& logger = log::Logger::instance();
    if (!logger.fileOpen()) return "memory only";
    return logger.scrub(logger.filePath());
}

}

CommandRouter::CommandRouter() {

    registerCommand({
        "new", {"n"},
        "/n",
        "Start (or restart) a game from the current editor position (standard position unless it's been edited and saved).",
        false, {AppState::MainMenu, AppState::InGame, AppState::InEditor},
        [](AppContext& ctx, const std::vector<std::string>&) -> CommandOutcome {

            std::string positionProblem = ctx.editorBoard.validationError();
            if (!positionProblem.empty()) return {false, "Can't start from this position: " + positionProblem};

            cancelPendingSearch(ctx, "");
            if (ctx.gameEngineWhite) ctx.gameEngineWhite->quit();
            if (ctx.gameEngineBlack) ctx.gameEngineBlack->quit();
            ctx.gameEngineWhite.reset();
            ctx.gameEngineBlack.reset();
            if (ctx.activeEngineSession) ctx.activeEngineSession->markNewGame();

            ctx.board = ctx.editorBoard;
            ctx.gameStartFen = ctx.board.toFEN();
            ctx.boardGeneration++;
            ctx.history.clear();
            ctx.redoStack.clear();
            resetRepetitionHistory(ctx);
            ctx.result = GameResult::ONGOING;
            ctx.resultReason.clear();
            ctx.selectedSquare.reset();
            ctx.currentGameMode = GameMode::PvP;
            ctx.state = AppState::InGame;
            ctx.clock.configure(ctx.timeControl, ctx.board.sideToMove(), std::chrono::steady_clock::now());
            LOG_INFO("game", "new game from editor position: " << ctx.gameStartFen);
            refreshGameResult(ctx);
            return {true, std::string("New game started. ") + (ctx.board.sideToMove() == Color::WHITE ? "White" : "Black") + " to move."};
        }
    });

    registerCommand({
        "resign", {"r"},
        "/r",
        "Resign the current game.",
        false, {AppState::InGame},
        [](AppContext& ctx, const std::vector<std::string>&) -> CommandOutcome {
            if (ctx.result != GameResult::ONGOING) {
                return {false, "The game has already ended."};
            }
            Color resigning = ctx.board.sideToMove();
            if (ctx.currentGameMode == GameMode::EvE) {
                return {false, "Resigning isn't available in EvE."};
            }
            if (ctx.currentGameMode == GameMode::PvE) {
                resigning = ctx.pveHumanIsWhite ? Color::WHITE : Color::BLACK;
            }
            ctx.result = (resigning == Color::WHITE) ? GameResult::BLACK_WINS : GameResult::WHITE_WINS;
            ctx.resultReason = "resignation";
            LOG_INFO("game", (resigning == Color::WHITE ? "white" : "black") << " resigned");
            std::string winner = (resigning == Color::WHITE) ? "Black" : "White";
            return {true, winner + " wins by resignation."};
        }
    });

    registerCommand({
        "draw", {"d"},
        "/d",
        "Offer a draw. The other side answers with a bare y or n.",
        false, {AppState::InGame},
        [](AppContext& ctx, const std::vector<std::string>&) -> CommandOutcome {
            if (ctx.result != GameResult::ONGOING) return {false, "The game has already ended."};
            if (ctx.confirm.active()) return {false, "A confirmation is already pending."};
            if (ctx.currentGameMode != GameMode::PvP) return {false, "Draw offers are only available between two players."};
            ctx.confirm.purpose = ConfirmPurpose::DrawOffer;
            ctx.confirm.prompt = "Offer a draw?";
            ctx.confirm.index = 0;
            return {true, "Draw offered."};
        }
    });

    registerCommand({
        "fen", {},
        "/fen",
        "Show the current position's FEN.",
        false, {AppState::InGame, AppState::InEditor, AppState::InAnalysis},
        [](AppContext& ctx, const std::vector<std::string>& args) -> CommandOutcome {
            if (!args.empty()) {
                return {false, "/fen takes no arguments. Use /e (menu) or /ifen (editor/analysis) to load a position."};
            }
            switch (ctx.state) {
                case AppState::InGame:     return {true, "FEN: " + ctx.board.toFEN()};
                case AppState::InEditor:   return {true, "FEN: " + ctx.editorBoard.toFEN()};
                case AppState::InAnalysis: return {true, "FEN: " + ctx.analysisBoard.toFEN()};
                default: return {false, "Not available here."};
            }
        }
    });

    registerCommand({
        "e", {"editor"},
        "/e <fen-string>",
        "Load a position into the editor from FEN.",
        false, {AppState::MainMenu},
        [](AppContext& ctx, const std::vector<std::string>& args) -> CommandOutcome {
            if (args.empty()) return {false, "Usage: /e <fen-string>"};
            std::string fenError;
            if (!ctx.editorBoard.loadFEN(joinFrom(args, 0), &fenError)) {
                return {false, "Invalid FEN: " + fenError};
            }
            ctx.state = AppState::InEditor;
            return {true, "Position loaded into the editor."};
        }
    });

    registerCommand({
        "ifen", {"importfen"},
        "/ifen <fen-string>",
        "Import a FEN into the editor or analysis position.",
        false, {AppState::InEditor, AppState::InAnalysis},
        [](AppContext& ctx, const std::vector<std::string>& args) -> CommandOutcome {
            if (args.empty()) return {false, "Usage: /ifen <fen-string>"};
            std::string fen = joinFrom(args, 0);
            std::string fenError;
            if (ctx.state == AppState::InEditor) {
                if (!ctx.editorBoard.loadFEN(fen, &fenError)) return {false, "Invalid FEN: " + fenError};
                return {true, "Editor position updated."};
            }
            Board candidate;
            if (!candidate.loadFEN(fen, &fenError)) return {false, "Invalid FEN: " + fenError};
            std::string analysisProblem = candidate.validationError();
            if (!analysisProblem.empty()) return {false, "Can't analyse this position: " + analysisProblem};
            ctx.analysisBoard = candidate;
            ctx.analysisHistory.clear();
            ctx.analysisRedo.clear();
            ctx.analysisInfoLines.clear();
            ctx.analysisEvalCache.clear();
            ctx.analysisHintFrom.reset();
            ctx.analysisHintTo.reset();
            return {true, "Analysis position updated."};
        }
    });

    registerCommand({
        "san", {},
        "/san",
        "Show the move list.",
        false, {AppState::InGame, AppState::InAnalysis},
        [](AppContext& ctx, const std::vector<std::string>& args) -> CommandOutcome {
            if (!args.empty()) {
                return {false, ctx.state == AppState::InAnalysis
                    ? "/san just shows the list here. Use /isan <move move ...> to add moves."
                    : "In-game, just type moves directly — /san only shows the list."};
            }
            const std::vector<HistoryEntry>& hist = (ctx.state == AppState::InGame) ? ctx.history : ctx.analysisHistory;
            if (hist.empty()) return {true, "No moves yet."};
            return {true, formatHistory(hist)};
        }
    });

    registerCommand({
        "isan", {"importsan"},
        "/isan <move move ...>",
        "Play a sequence of SAN moves onto the analysis position.",
        false, {AppState::InAnalysis},
        [](AppContext& ctx, const std::vector<std::string>& args) -> CommandOutcome {
            if (args.empty()) return {false, "Usage: /isan e4 e5 Nf3 ..."};
            ctx.analysisRedo.clear();
            ctx.analysisInfoLines.clear();
            ctx.analysisEvalCache.clear();
            ctx.analysisHintFrom.reset();
            ctx.analysisHintTo.reset();
            return applyMoveSequence(ctx.analysisBoard, ctx.analysisHistory, args);
        }
    });

    registerCommand({
        "gm", {},
        "/gm <rule> <value>",
        "Set a game rule: show_legal_moves, show_all_legal_moves, fifty_move_rule, threefold_repetition, hints_enabled, undo_redo_enabled — each <true|false>.",
        false, {AppState::InGame, AppState::InEditor},
        [](AppContext& ctx, const std::vector<std::string>& args) -> CommandOutcome {
            if (args.size() != 2) {
                return {false, "Usage: /gm <rule> <value>. Example: /gm show_legal_moves true"};
            }
            std::string rule = toLower(args[0]);
            if (rule == "variant") {
                return {false, "Variant selection (Chess960, King of the Hill, etc.) isn't implemented yet."};
            }
            bool value;
            if (rule == "show_legal_moves") {
                if (!parseBool(args[1], value)) return {false, "Expected true/false for show_legal_moves."};
                ctx.rules.showLegalMoves = value;
                return {true, std::string("show_legal_moves set to ") + (value ? "true" : "false") + "."};
            }
            if (rule == "show_all_legal_moves") {
                if (!parseBool(args[1], value)) return {false, "Expected true/false for show_all_legal_moves."};
                ctx.rules.showAllLegalMoves = value;
                return {true, std::string("show_all_legal_moves set to ") + (value ? "true" : "false") + "."};
            }
            if (rule == "fifty_move_rule") {
                if (!parseBool(args[1], value)) return {false, "Expected true/false for fifty_move_rule."};
                ctx.rules.fiftyMoveRule = value;
                return {true, std::string("fifty_move_rule set to ") + (value ? "true" : "false") + "."};
            }
            if (rule == "threefold_repetition") {
                if (!parseBool(args[1], value)) return {false, "Expected true/false for threefold_repetition."};
                ctx.rules.threefoldRepetition = value;
                return {true, std::string("threefold_repetition set to ") + (value ? "true" : "false") + "."};
            }
            if (rule == "hints_enabled") {
                if (!parseBool(args[1], value)) return {false, "Expected true/false for hints_enabled."};
                ctx.rules.hintsEnabled = value;
                return {true, std::string("hints_enabled set to ") + (value ? "true" : "false") + "."};
            }
            if (rule == "undo_redo_enabled") {
                if (!parseBool(args[1], value)) return {false, "Expected true/false for undo_redo_enabled."};
                ctx.rules.undoRedoEnabled = value;
                return {true, std::string("undo_redo_enabled set to ") + (value ? "true" : "false") + "."};
            }
            return {false, "Unknown rule: '" + args[0] + "'."};
        }
    });

    registerCommand({
        "settings", {"s"},
        "/s",
        "Open Engine Settings (works from anywhere except mid-game in PvE/EvE; /exit or Escape closes it and returns you here).",
        true, {},
        [](AppContext& ctx, const std::vector<std::string>&) -> CommandOutcome {
            if (ctx.state == AppState::InGame && ctx.currentGameMode != GameMode::PvP) {
                return {false, "/s is disabled during a PvE/EvE game — the engine is busy playing."};
            }
            openEnginePicker(ctx, EngineSettingsOverlay::PickTarget::None);
            return {true, "Engine settings opened."};
        }
    });

    registerCommand({
        "sendraw", {},
        "/sendraw <text...>",
        "Sends a raw line straight to the default engine's stdin and shows whatever it sends back, completely unmodified.",
        true, {},
        [](AppContext& ctx, const std::vector<std::string>& args) -> CommandOutcome {
            if (args.empty()) return {false, "Usage: /sendraw <text>  e.g. /sendraw isready"};
            std::string error;
            if (!ensureActiveEngineSession(ctx, error)) return {false, error};

            std::string raw = joinFrom(args, 0);
            std::vector<std::string> lines = ctx.activeEngineSession->sendRawAndCollect(raw);
            bool stillAlive = ctx.activeEngineSession->alive();

            std::ostringstream out;
            for (size_t i = 0; i < lines.size(); i++) { if (i) out << "\n"; out << lines[i]; }
            if (lines.empty()) out << "(no reply)";
            if (!stillAlive) {
                ctx.activeEngineSession.reset();
                out << "\n[engine session ended — it will restart automatically next time]";
            }
            return {true, out.str()};
        }
    });

    registerCommand({
        "eval", {},
        "/eval",
        "Asks the Analysis engine to evaluate the position and highlights its best move.",
        false, {AppState::InAnalysis},
        [](AppContext& ctx, const std::vector<std::string>&) -> CommandOutcome {
            return runAnalysisEval(ctx);
        }
    });

    registerCommand({
        "hint", {},
        "/hint",
        "Asks an engine for a move in the current position and highlights it on the board for a few seconds. PvP/PvE only.",
        false, {AppState::InGame},
        [](AppContext& ctx, const std::vector<std::string>&) -> CommandOutcome {
            return runHint(ctx);
        }
    });

    registerCommand({
        "theme", {},
        "/theme s|p|showcoordinates ...",
        "/theme s <light-hex> <dark-hex> | /theme p <white-hex> <black-hex> | /theme p shape <normal|letter|blindfold> | /theme showcoordinates <true|false>",
        true, {},
        [](AppContext& ctx, const std::vector<std::string>& args) -> CommandOutcome {
            if (args.empty() || (args[0] != "s" && args[0] != "p" && toLower(args[0]) != "showcoordinates")) {
                return {false, "Usage: /theme s <light-hex> <dark-hex>  or  /theme p <white-hex> <black-hex>  or  /theme p shape <normal|letter|blindfold>  or  /theme showcoordinates <true|false>"};
            }

            if (toLower(args[0]) == "showcoordinates") {
                bool value;
                if (args.size() != 2 || !parseBool(args[1], value)) {
                    return {false, "Usage: /theme showcoordinates <true|false>"};
                }
                ctx.settings.theme.showCoordinates = value;
                saveSettings(ctx.settings);
                return {true, std::string("Show coordinates set to ") + (value ? "true" : "false") + "."};
            }

            if (args[0] == "s") {
                if (args.size() != 3 || !ui::isValidHex(args[1]) || !ui::isValidHex(args[2])) {
                    return {false, "Usage: /theme s <light-hex> <dark-hex>, e.g. /theme s EBECD0 779556"};
                }
                ctx.settings.theme.lightSquare = ui::hexToRgb(args[1]);
                ctx.settings.theme.darkSquare = ui::hexToRgb(args[2]);
                saveSettings(ctx.settings);
                return {true, "Square colors updated."};
            }

            if (args.size() == 3 && toLower(args[1]) == "shape") {
                std::string shape = toLower(args[2]);
                if (shape == "normal") ctx.settings.theme.pieceShape = ui::PieceShape::Normal;
                else if (shape == "letter") ctx.settings.theme.pieceShape = ui::PieceShape::Letter;
                else if (shape == "blindfold") ctx.settings.theme.pieceShape = ui::PieceShape::Blindfold;
                else return {false, "Shape must be one of: normal, letter, blindfold."};
                saveSettings(ctx.settings);
                return {true, "Piece shape set to " + shape + "."};
            }

            if (args.size() != 3 || !ui::isValidHex(args[1]) || !ui::isValidHex(args[2])) {
                return {false, "Usage: /theme p <white-hex> <black-hex>  or  /theme p shape <normal|letter|blindfold>"};
            }
            ui::RGB whiteIn = ui::hexToRgb(args[1]);
            ui::RGB blackIn = ui::hexToRgb(args[2]);
            double threshold = ui::rgbToHsl(ctx.settings.theme.pieceBoundary).l;
            bool whiteAdjusted = ui::rgbToHsl(whiteIn).l <= threshold;
            bool blackAdjusted = ui::rgbToHsl(blackIn).l >= threshold;

            ctx.settings.theme.whitePiecePreference = whiteIn;
            ctx.settings.theme.blackPiecePreference = blackIn;
            saveSettings(ctx.settings);

            std::string msg = "Piece colors updated.";
            if (whiteAdjusted || blackAdjusted) {
                msg += " (Adjusted to stay on the correct side of the boundary: ";
                if (whiteAdjusted) msg += "white lightened";
                if (whiteAdjusted && blackAdjusted) msg += ", ";
                if (blackAdjusted) msg += "black darkened";
                msg += ".)";
            }
            return {true, msg};
        }
    });

    registerCommand({
        "exit", {"quit"},
        "/exit",
        "Close settings if open; otherwise leave the current mode (or quit from the main menu).",
        true, {},
        [](AppContext& ctx, const std::vector<std::string>&) -> CommandOutcome {
            if (ctx.settingsOpen) {
                ctx.settingsOpen = false;
                ctx.engineSettingsUi.pane = EngineSettingsPane::EngineList;
                return {true, "Settings closed."};
            }
            if (ctx.state == AppState::MainMenu) {
                ctx.quitRequested = true;
                return {true, "Goodbye."};
            }
            if (ctx.state == AppState::InPuzzle) {
                leavePuzzleScreen(ctx);
                return {true, "Left the puzzle."};
            }
            if (ctx.state == AppState::InAnalysis) {
                ctx.analysisHintFrom.reset();
                ctx.analysisHintTo.reset();
                ctx.analysisInfoLines.clear();
            }
            if (ctx.state == AppState::InGame && ctx.currentGameMode != GameMode::PvP) {
                if (ctx.gameEngineWhite) ctx.gameEngineWhite->quit();
                if (ctx.gameEngineBlack) ctx.gameEngineBlack->quit();
                ctx.gameEngineWhite.reset();
                ctx.gameEngineBlack.reset();
            }
            ctx.state = AppState::MainMenu;
            ctx.selectedSquare.reset();
            return {true, "Returned to the main menu."};
        }
    });

    registerCommand({
        "help", {"h", "?"},
        "/help",
        "List commands available right now.",
        true, {},
        [this](AppContext& ctx, const std::vector<std::string>&) -> CommandOutcome {
            std::ostringstream out;
            out << "Commands in " << appStateName(ctx.state) << ": ";
            bool first = true;
            for (const CommandSpec* spec : commandsFor(ctx.state)) {
                if (!first) out << " | ";
                out << spec->syntax;
                first = false;
            }
            return {true, out.str()};
        }
    });

    registerCommand({
        "a", {"analysis"},
        "/a",
        "Menu: start a blank analysis session. Game: review the just-finished game in Analysis.",
        false, {AppState::MainMenu, AppState::InGame},
        [](AppContext& ctx, const std::vector<std::string>&) -> CommandOutcome {
            if (ctx.state == AppState::InGame && ctx.result == GameResult::ONGOING) {
                return {false, "Finish the current game first (resign, checkmate, etc.) before entering Analysis."};
            }
            if (ctx.state == AppState::InGame) {
                if (ctx.gameStartFen.empty() || !ctx.analysisBoard.loadFEN(ctx.gameStartFen)) ctx.analysisBoard.setStartPosition();
                ctx.analysisHistory.clear();
                for (const HistoryEntry& h : ctx.history) {
                    UndoInfo undo;
                    ctx.analysisBoard.makeMove(h.move, undo);
                    ctx.analysisHistory.push_back(HistoryEntry{h.move, h.san, h.movedBy, undo, ClockSnapshot{}});
                }
            } else {
                ctx.analysisBoard.setStartPosition();
                ctx.analysisHistory.clear();
            }
            ctx.analysisRedo.clear();
            ctx.analysisInfoLines.clear();
            ctx.analysisEvalCache.clear();
            ctx.analysisHintFrom.reset();
            ctx.analysisHintTo.reset();
            ctx.analysisList.index = 0;
            ctx.analysisMenuFocused = false;
            ctx.state = AppState::InAnalysis;
            return {true, "Entered Analysis."};
        }
    });

    registerCommand({
        "debug", {},
        "/debug [on|off]",
        "Developer mode: shows a technical side panel and writes the debug log. No argument toggles it.",
        true, {},
        [](AppContext& ctx, const std::vector<std::string>& args) -> CommandOutcome {
            log::Logger& logger = log::Logger::instance();
            bool turnOn = !ctx.debug.panel;
            if (!args.empty()) {
                std::string word = toLower(args[0]);
                if (word == "on") turnOn = true;
                else if (word == "off") turnOn = false;
                else return {false, "Usage: /debug [on|off]"};
            }
            if (turnOn) {
                ctx.debug.panel = true;
                log::Level level = logger.level() == log::Level::Off ? log::Level::Info : logger.level();
                bool fileOk = logger.configure(level, logger.preferredPath());
                LOG_INFO("debug", "developer mode on, log level " << log::levelName(logger.level()));
                persistDebugSettings(ctx);
                return {true, std::string("Debug on. Log level ") + log::levelName(logger.level()) + ", "
                              + (fileOk ? "file: " + logTargetText() : std::string("the log file couldn't be opened (memory only)")) + "."};
            }
            LOG_INFO("debug", "developer mode off");
            ctx.debug.panel = false;
            logger.configure(log::Level::Off, "");
            persistDebugSettings(ctx);
            return {true, "Debug off. Logging stopped."};
        }
    });

    registerCommand({
        "loglevel", {"ll"},
        "/loglevel [off|error|warn|info|debug|trace]",
        "Show or set how much is written to the debug log. TRACE also records every engine line.",
        true, {},
        [](AppContext& ctx, const std::vector<std::string>& args) -> CommandOutcome {
            log::Logger& logger = log::Logger::instance();
            if (args.empty()) {
                return {true, std::string("Log level: ") + log::levelName(logger.level()) + " (" + logTargetText() + ")."};
            }
            auto level = log::parseLevel(args[0]);
            if (!level) return {false, "Unknown level. Use off, error, warn, info, debug or trace."};
            bool fileOk = logger.configure(*level, logger.preferredPath());
            if (*level != log::Level::Off) LOG_INFO("debug", "log level set to " << log::levelName(*level));
            persistDebugSettings(ctx);
            if (*level == log::Level::Off) return {true, "Logging is off."};
            return {true, std::string("Log level ") + log::levelName(*level) + ", "
                          + (fileOk ? "file: " + logTargetText() : std::string("the log file couldn't be opened (memory only)")) + "."};
        }
    });

    registerCommand({
        "log", {},
        "/log [lines|clear|path]",
        "Debug log: set how many log lines the debug panel shows (1-30), clear the in-memory lines, or show the file path.",
        true, {},
        [](AppContext& ctx, const std::vector<std::string>& args) -> CommandOutcome {
            log::Logger& logger = log::Logger::instance();
            if (args.empty() || args[0] == "path") {
                std::ostringstream msg;
                msg << "Log: level " << log::levelName(logger.level()) << ", " << logger.totalEntries() << " entries, " << logTargetText()
                    << ". The panel shows the last " << ctx.debug.logLines << " lines (/log <1-30>).";
                return {true, msg.str()};
            }
            if (args[0] == "clear") {
                logger.clearMemory();
                return {true, "Cleared the log lines held in memory (the file is untouched)."};
            }
            int lines = 0;
            try { lines = std::stoi(args[0]); } catch (...) { return {false, "Usage: /log [lines|clear|path]"}; }
            if (lines < DebugState::kMinLogLines || lines > DebugState::kMaxLogLines) return {false, "Choose between 1 and 30 lines."};
            ctx.debug.logLines = lines;
            ctx.debug.panel = true;
            return {true, "The debug panel now shows " + std::to_string(lines) + " log line(s)."
                          + (logger.level() == log::Level::Off ? " Logging is off - use /loglevel info." : "")};
        }
    });
}

void CommandRouter::registerCommand(CommandSpec spec) {
    commands_.push_back(std::move(spec));
}

const CommandSpec* CommandRouter::findByToken(const std::string& token) const {
    std::string lower = toLower(token);
    for (const CommandSpec& spec : commands_) {
        if (spec.name == lower) return &spec;
        for (const std::string& alias : spec.aliases) {
            if (alias == lower) return &spec;
        }
    }
    return nullptr;
}

bool CommandRouter::tryHandle(const std::string& input, AppContext& ctx, CommandOutcome& outcome) const {
    if (input.empty() || input[0] != '/') return false;

    std::vector<std::string> tokens = tokenize(input.substr(1));
    if (tokens.empty()) {
        outcome = {false, "Empty command."};
        return true;
    }

    const CommandSpec* spec = findByToken(tokens[0]);
    if (!spec) {
        outcome = {false, "Unknown command: /" + tokens[0] + ". Type /help for a list."};
        return true;
    }

    if (!spec->allowedIn(ctx.state)) {
        outcome = {false, "/" + spec->name + " isn't available in " + appStateName(ctx.state) + "."};
        return true;
    }

    std::vector<std::string> args(tokens.begin() + 1, tokens.end());
    outcome = spec->handler(ctx, args);
    return true;
}

std::vector<const CommandSpec*> CommandRouter::commandsFor(AppState state) const {
    std::vector<const CommandSpec*> result;
    for (const CommandSpec& spec : commands_) {
        if (spec.allowedIn(state)) result.push_back(&spec);
    }
    return result;
}

}
