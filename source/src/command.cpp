// command.cpp
// Chess by ax82l
#include "command.hpp"
#include "color_theme.hpp"
#include "notation.hpp"
#include <algorithm>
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
}

CommandRouter::CommandRouter() {
    // --- /n (new game) ---
    registerCommand({
        "new", {"n"},
        "/n",
        "Start a new game.",
        false, {AppState::MainMenu, AppState::InGame},
        [](AppContext& ctx, const std::vector<std::string>&) -> CommandOutcome {
            ctx.board.setStartPosition();
            ctx.history.clear();
            ctx.result = GameResult::ONGOING;
            ctx.resultReason.clear();
            ctx.state = AppState::InGame;
            return {true, "New game started. White to move."};
        }
    });

    // --- /r (resign) ---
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
            ctx.result = (resigning == Color::WHITE) ? GameResult::BLACK_WINS : GameResult::WHITE_WINS;
            ctx.resultReason = "resignation";
            std::string winner = (resigning == Color::WHITE) ? "Black" : "White";
            return {true, winner + " wins by resignation. Type /n for a new game."};
        }
    });

    // --- /d (draw) ---
    registerCommand({
        "draw", {"d"},
        "/d",
        "Offer a draw. (Not implemented yet — will require the other side's agreement.)",
        false, {AppState::InGame},
        [](AppContext&, const std::vector<std::string>&) -> CommandOutcome {
            return {false, "Draw offers aren't implemented yet. Coming in a future version."};
        }
    });

    // --- /fen (read-only: shows the FEN of whatever position is active) ---
    registerCommand({
        "fen", {},
        "/fen",
        "Show the current position's FEN (in-game or in the editor).",
        false, {AppState::InGame, AppState::InEditor},
        [](AppContext& ctx, const std::vector<std::string>& args) -> CommandOutcome {
            if (!args.empty()) {
                return {false, "/fen just shows the current FEN now. Use /e <fen-string> to load a new position."};
            }
            if (ctx.state == AppState::InGame) return {true, "FEN: " + ctx.board.toFEN()};
            return {true, "FEN: " + ctx.editorBoard.toFEN()};
        }
    });

    // --- /e (editor: load a position from FEN) ---
    registerCommand({
        "e", {"editor"},
        "/e <fen-string>",
        "Load a position into the editor from FEN.",
        false, {AppState::MainMenu, AppState::InEditor},
        [](AppContext& ctx, const std::vector<std::string>& args) -> CommandOutcome {
            if (args.empty()) {
                return {false, "Usage: /e <fen-string>"};
            }
            std::ostringstream joined;
            for (size_t i = 0; i < args.size(); i++) {
                if (i) joined << " ";
                joined << args[i];
            }
            if (!ctx.editorBoard.loadFEN(joined.str())) {
                return {false, "That FEN string couldn't be parsed."};
            }
            ctx.state = AppState::InEditor;
            ctx.editorHistory.clear();
            return {true, "Position loaded into the editor. Use /san <move> <move> ... to add moves."};
        }
    });

    // --- /san (in-game: show move history. in-editor: append SAN moves) ---
    registerCommand({
        "san", {},
        "/san [move move ...]",
        "In-game: show the move list. In the editor: play a sequence of SAN moves onto the loaded position.",
        false, {AppState::InGame, AppState::InEditor},
        [](AppContext& ctx, const std::vector<std::string>& args) -> CommandOutcome {
            auto formatHistory = [](const std::vector<HistoryEntry>& hist) {
                std::ostringstream out;
                for (size_t i = 0; i < hist.size(); i++) {
                    if (i % 2 == 0) out << (i / 2 + 1) << ". ";
                    out << hist[i].san << " ";
                }
                return out.str();
            };

            if (ctx.state == AppState::InGame) {
                if (!args.empty()) {
                    return {false, "In-game, just type moves directly (no /san needed). "
                                   "/san with move arguments only works in the editor."};
                }
                if (ctx.history.empty()) return {true, "No moves played yet."};
                return {true, formatHistory(ctx.history)};
            }

            // InEditor
            if (args.empty()) {
                if (ctx.editorHistory.empty()) return {true, "No moves added yet. Usage: /san e4 e5 Nf3 ..."};
                return {true, formatHistory(ctx.editorHistory)};
            }

            int applied = 0;
            for (const std::string& token : args) {
                std::vector<Move> legalMoves = ctx.editorBoard.generateLegalMoves();
                annotateCheckFlags(ctx.editorBoard, legalMoves);
                auto matched = parseUserMove(token, legalMoves, ctx.editorBoard);
                if (!matched) {
                    std::ostringstream msg;
                    msg << "Stopped at move " << (applied + 1) << " (\"" << token << "\"): not legal here. "
                        << applied << " move(s) applied.";
                    return {applied > 0, msg.str()};
                }
                std::string san = moveToSAN(ctx.editorBoard, *matched, legalMoves);
                Color mover = ctx.editorBoard.sideToMove();
                UndoInfo undo;
                ctx.editorBoard.makeMove(*matched, undo);
                ctx.editorHistory.push_back(HistoryEntry{*matched, san, mover});
                applied++;
            }
            std::ostringstream msg;
            msg << "Applied " << applied << " move(s). FEN: " << ctx.editorBoard.toFEN();
            return {true, msg.str()};
        }
    });

    // --- /piece (piece colors, bounded to their own half of the lightness scale) ---
    registerCommand({
        "piece", {},
        "/piece <white-hex> <black-hex>",
        "Set piece colors. White always stays on the light side of the boundary, black on the dark side.",
        true, {},
        [](AppContext& ctx, const std::vector<std::string>& args) -> CommandOutcome {
            if (args.size() != 2) {
                return {false, "Usage: /piece <white-hex> <black-hex>, e.g. /piece FFFFFF 111111"};
            }
            if (!ui::isValidHex(args[0]) || !ui::isValidHex(args[1])) {
                return {false, "Both colors must be valid hex codes."};
            }
            ui::RGB whiteIn = ui::hexToRgb(args[0]);
            ui::RGB blackIn = ui::hexToRgb(args[1]);
            double threshold = ui::rgbToHsl(ctx.settings.theme.pieceBoundary).l;

            bool whiteAdjusted = ui::rgbToHsl(whiteIn).l <= threshold;
            bool blackAdjusted = ui::rgbToHsl(blackIn).l >= threshold;

            ctx.settings.theme.whitePiecePreference = whiteIn;
            ctx.settings.theme.blackPiecePreference = blackIn;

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

    // --- /gm (game rule) ---
    registerCommand({
        "gm", {},
        "/gm <rule> <value>",
        "Set a game rule. Currently supported: showlegalmoves <true|false>.",
        false, {AppState::MainMenu, AppState::InGame},
        [](AppContext& ctx, const std::vector<std::string>& args) -> CommandOutcome {
            if (args.size() != 2) {
                return {false, "Usage: /gm <rule> <value>. Example: /gm showlegalmoves true"};
            }
            std::string rule = toLower(args[0]);
            if (rule == "showlegalmoves") {
                bool value;
                if (!parseBool(args[1], value)) {
                    return {false, "Expected true/false for showlegalmoves."};
                }
                ctx.rules.showLegalMoves = value;
                return {true, std::string("showlegalmoves set to ") + (value ? "true" : "false") + "."};
            }
            return {false, "Unknown rule: '" + args[0] + "'."};
        }
    });

    // --- /s (settings overlay) ---
    registerCommand({
        "settings", {"s"},
        "/s",
        "Open settings (works from anywhere; /exit closes it and returns you here).",
        true, {},
        [](AppContext& ctx, const std::vector<std::string>&) -> CommandOutcome {
            ctx.settingsOpen = true;
            return {true, "Settings opened. Try /theme <light-hex> <dark-hex>, or /exit to close."};
        }
    });

    // --- /theme ---
    registerCommand({
        "theme", {},
        "/theme <light-hex> <dark-hex>",
        "Set board colors, e.g. /theme EBECD0 779556",
        true, {},
        [](AppContext& ctx, const std::vector<std::string>& args) -> CommandOutcome {
            if (args.size() != 2) {
                return {false, "Usage: /theme <light-hex> <dark-hex>, e.g. /theme EBECD0 779556"};
            }
            if (!ui::isValidHex(args[0]) || !ui::isValidHex(args[1])) {
                return {false, "Both colors must be valid hex codes (e.g. #EBECD0 or EBECD0)."};
            }
            ctx.settings.theme.lightSquare = ui::hexToRgb(args[0]);
            ctx.settings.theme.darkSquare = ui::hexToRgb(args[1]);
            return {true, "Theme updated."};
        }
    });

    // --- /exit ---
    registerCommand({
        "exit", {"quit"},
        "/exit",
        "Close settings if open; otherwise leave the current mode (or quit from the main menu).",
        true, {},
        [](AppContext& ctx, const std::vector<std::string>&) -> CommandOutcome {
            if (ctx.settingsOpen) {
                ctx.settingsOpen = false;
                return {true, "Settings closed."};
            }
            if (ctx.state == AppState::MainMenu) {
                ctx.quitRequested = true;
                return {true, "Goodbye."};
            }
            // Leaving InGame this way abandons the game without recording a
            // result. A confirmation prompt is a reasonable future addition.
            ctx.state = AppState::MainMenu;
            return {true, "Returned to the main menu."};
        }
    });

    // --- /help ---
    registerCommand({
        "help", {"h", "?"},
        "/help",
        "List commands available right now.",
        true, {},
        [this](AppContext& ctx, const std::vector<std::string>&) -> CommandOutcome {
            std::ostringstream out;
            out << "Commands available in " << appStateName(ctx.state) << ":\n";
            for (const CommandSpec* spec : commandsFor(ctx.state)) {
                out << "  " << spec->syntax << " - " << spec->description << "\n";
            }
            return {true, out.str()};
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

} // namespace chess
