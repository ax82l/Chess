# CHANGELOG.md
# Copyright (C) 2026 ax82l

## [0.4.0] 2026-12-31

### Fixed (rules and core):
- No castling with the king off its home rank; FEN must have 8 ranks of 8 files; invalid en passant squares are ignored.
- Insufficient material draws, and flag fall against a side that cannot mate is a draw.
- Castling rights that engines cannot handle are no longer sent to them; atomic board revision; the mate solver can be cancelled.

### Fixed (terminal):
- PvE Undo/Redo steps back to your own turn; draw offers only in PvP; New game keeps the mode.
- Stale analysis evaluations, `/sendraw go infinite` freeze, redraw on resize, long escape sequences.
- Leaving a puzzle unfinished counts as a failure.

### Android:
- English interface only; messages drawn by the app instead of system Toasts.
- Terminal-style layout: editor palette, clocks around the board, inline promotion and confirmations, rule saving,
  per-engine UCI options, default engine.
- Fixed puzzle mode sticking, Theme/Analysis changing the game, moving engine pieces, resign/draw not ending the game,
  engines ignoring the clock, lost state, and clocks after loading.
- Release build, optional release signing, extra Stockfish build for CPUs with dot product.

### Other:
- Engine folder is now `builtin_engine/`. Retired faulty puzzles are filtered from old banks. Link-time optimisation.
- CI: separate unpack, Android and terminal jobs; terminal tests also run with sanitizers.

## [0.4.0.p11] 2026-11-08

### Added (developer tools, nothing changes for a player who never turns them on):
- **Debug log** (`logger.hpp/cpp`): thread-safe, five levels (error, warn, info, debug, trace), off by default. It writes to `~/.chess_by_ax82l_debug.log` (mode 0600, one line per write so a crash loses nothing, rotated to `.log.1` at 1 MB) and keeps the last 200 lines in memory for the panel. Control characters in logged text are replaced, lines are cut at 1000 characters, and the home directory is shown as `~`.
- **What is logged:** every UCI line sent to or read from an engine (`go`, `stop`, `bestmove` at info; `position`, `setoption`, `isready`, `ucinewgame`, `readyok` at debug; engine `info` and `option` lines at trace, with `info` limited to about 4 per second and a count of the skipped ones); engine connect, handshake, errors, abandoned searches and discarded stale `bestmove`s; every move, undo, redo, resignation, flag fall, forfeit and game result; hint/eval searches armed, finished, cancelled or stopped by the hard timeout; ignored engine moves from an outdated position; profile and bank loads and saves, failed file commits; the puzzle generator starting, stopping, widening and what it produced. A fatal signal writes `CRASH caught signal N` straight to the file from the signal handler.
- **Debug panel:** `/debug` (or `--debug`) shows, beside the board when the terminal is at least ~90 columns wide and under it otherwise: screen and mode, ply, board revision and generation, FEN fields, a stable position hash, legal-move count and check, clocks, the pending search, each engine's status with depth, nps and hash use, puzzle bank and generator figures, terminal size, the FEN, the last UCI lines and the last log lines. On menus a one-line footer shows the log level and file.
- **Commands:** `/debug [on|off]` (turning it on starts logging at info if it was off; off stops logging), `/loglevel [off|error|warn|info|debug|trace]`, `/log [n|clear|path]` (n = how many log lines the panel shows, 1-30). All three work on every screen, and the choice is saved in the settings file (`debug_panel`, `log_level`).
- **Command line:** `--debug`, `--log-level=LEVEL`, `--log-file=PATH`, `--help`. Flags win over the saved settings for that run and do not change them; an unknown option prints the usage and exits with status 2.
- Tests: new `test_log` (levels, file format, filtering, sanitising, `~` scrubbing, memory cap, rotation, 4 threads x 250 lines, crash note, unwritable path, UCI trace at each level against `fake_engine.sh`, stale-bestmove and failure lines, panel content and edge cases, settings round trip, the three commands, game logging).

## [0.4.0.p10] 2026-10-04

### Fixed (from the phase 10 QA pass):
- **P10-001** A profile or bank file containing `nan`, `inf` or `1e999` for rating, deviation or volatility used to load as-is and turn the shown rating into -2147483648 after one attempt. Non-finite values now fall back to the defaults, a bank line with a non-finite rating is rejected, and `applyAttempt` keeps the previous ratings if a Glicko-2 update ever returns a non-finite value.
- **P10-002** Integer fields in the profile (`solved`, `failed`, `streak`, `seconds`, history...) wrapped around on overflow (`solved=99999999999` loaded as 1215752191). They are clamped to the int range now.
- **P10-003** `Board::loadFEN` silently accepted an invalid side token (`x`), an invalid en-passant token (`z9`) and unsupported castling letters (`AHah`, which dropped the rights without a word). These are syntax errors and are now rejected. Legality (no kings, two kings, side-not-to-move in check, pawns on the back rank) stays accepted by `loadFEN` on purpose, because the position editor builds half-finished positions; the new `Board::validationError()` checks it, and it is applied where a position becomes playable: `/n` (new game from the editor) and `/ifen` in Analysis.
- **P10-004** Signed overflow on huge halfmove/fullmove counters (`board.cpp`, found with UBSan). Counters are clamped when read (halfmove 0-9999, fullmove 1-999999) and saturate when incremented.
- **P10-006** Shutdown order: the puzzle worker was stopped and the profile/bank saved after the terminal had already been restored, so a Ctrl+C in that window could kill the process before the save. Both now happen while the terminal guards are still alive.
- **P10-007** Profile and bank files are written with flush check + `fsync` before the rename (new `durable_file.hpp/cpp`, same pattern as the settings file), so a crash or power loss cannot leave a renamed empty file.
- **P10-008** `test_puzzle` no longer fails under sanitizers on a slow single core (wait deadlines raised to 240 s).
- Shadowed lambda parameter in `color_theme.cpp` (the only compiler warning left in the project).

### Changed :
- **License file renamed** from `license.txt` to `LICENSE` (the standard name); the About -> View Full License screen now loads `LICENSE`. The GPL notice was added to `CMakeLists.txt` and `tests/fake_engine.sh`, and a short `README.md` was added.
- **Why:** with Hardest (+400) on a 2009 profile the background generator wanted 2000-2899 and found nothing in a minute (8 threads, 55 games). The old source (blunders in weak self-play games) almost never produces puzzles that hard: about 5 of the 410 shipped puzzles were above 1500.
- **Mate hunt in real games:** every position of every self-play game is checked with the exact forced-mate solver (mate in 2-3); only positions that really have a forced mate go to the expensive verification.
- **Synthetic tactical positions:** small random positions (kings plus a few pieces, no pawns on the back ranks), the exact solver looks for forced mates of 2-5 moves, a retrograde step invents the opponent's last move so the puzzle still starts with a move being played, and the same strict search verifies the solution. Roughly 100 puzzles per minute per core instead of about one. `GeneratorConfig` has `syntheticShare` (60 %), `mateHunt`, `mateHuntMaxMoves`, `syntheticSamples`, `syntheticMaxMoves`.
- **Mate ratings follow the mate length** (the search depth at which a mate becomes visible is erratic, so it no longer sets the rating alone): mate in 2 is around 800, in 3 around 1200, in 4 around 1550.
- **Wanted range widens by itself:** if the generator finds nothing for 45 s, it accepts any rating that still has room in the bank, and the panel says so.
- **Bug fixed in the generator:** a mate puzzle with more than one first move that mates in the same number of moves was accepted, but the puzzle screen only accepts the stored move, so a correct answer could be marked wrong. For mates longer than one move the first move must now be unique.
- **Starter set rebuilt:** 801 puzzles (was 410). 11 shipped mate puzzles with an equally good alternative mate (`dw5gqj mdxxxx xmj46v 89670l edz84g 4palkl yfrunb 2l5xli pw834d tkl6iu 13833t`) and 2 whose stored move was not clearly best (`ynyymx wnkg8c`) were removed; 58 puzzles are rated 1700 or more (there were 3).
- Tests: random tactical positions are valid, the retrograde move rebuilds the position, mate rating grows with length, synthetic puzzles are sound, generated mates never have equal alternatives (checked independently), the rating filter applies, the wanted range widens, the shipped seed loads and is legal.

### Changed:
- **Background generation is Off by default** and now uses the CPU properly: a pool of low-priority threads (one per core, at most 8, about 20 MB of search tables each) with a shared duplicate check and aggregated statistics. The profile key was renamed to `bgGeneration`, so everybody starts Off once; turn it on again in Puzzles -> Generate in background.
- **Background generation works from any screen**, including the middle of a game against a stockfish-style engine. The puzzle data is loaded at start-up, the worker is started/stopped by the setting and by how many unplayed puzzles you have near your level, new puzzles are collected and saved (at most every 30 s, and on exit) wherever you are. Pressing Start with nothing to play still generates on demand, even if the option is Off.
- The generator details panel also shows the thread count.
- **EvE**: no board cursor and no selection; the arrows move only between Stop, New game and Exit (Escape/Left cannot move the focus to the board). The game-menu index is clamped when the number of items changes.
- **Text screens** (Help, About, License, Puzzle statistics) show 22 lines instead of 14, same scrolling logic. In About, `[ View Full License ]` now sits right under `[ Exit ]` at the top.
- Version string: `0.4.0-dev-phase10`.

### Tests:
- `test_board` +3 groups (FEN syntax errors, clamped counters, `validationError`), `test_game` +1 (EvE is menu-only), `test_puzzle` +8 (non-finite values, integer clamping, default-off and key rename, truncated and empty profile files, `commitTempFile`, worker running outside the puzzle screens and stopping when switched off, several threads without duplicate puzzles).

## [0.4.0.p9] 2026-10-03

### Added:
- **Puzzles** (main menu -> Puzzles). Rated tactics puzzles with adaptive difficulty. The opponent plays the move that created the position, then you must find the best move and every follow-up; the opponent's replies are played automatically. A wrong move fails the puzzle (you may keep trying), any move that gives checkmate is accepted, Hint (piece, then move), Solution and Skip count as a failure. After a puzzle: your rating change, the puzzle's rating change, its id and its themes. Typed moves (T) work too. Setup screen: Start, Difficulty (Easiest -400 / Easier -200 / Normal / Harder +200 / Hardest +400 relative to your rating), Theme filter, background generation on/off, Statistics, Reset rating.
- **Glicko-2 ratings** (`glicko2.hpp/cpp`, verified against the worked example in Glickman's paper). You and every puzzle have a rating, deviation and volatility; each attempt is one rating period, the player is shown as `rating +- deviation` and flagged provisional while the deviation is above 110. Puzzle ratings start from an estimate (`puzzle_difficulty`: solution depth, length, branching, quiet first move, sacrifices, themes...) and are corrected by real results.
- **Statistics screen**: rating, peak, solved/attempted, streak, average time, a sparkline of the last 60 ratings, per-theme results and the bank size per 100-point rating bucket.
- **Bitboard core** (`bb_types`, `bb_attacks`, `bb_position`, `bb_eval`, `bb_search`), separate from `Board`: magic bitboards, legal move generation with pin/check masks, zobrist keys, make/unmake, repetition and insufficient material. Verified by perft on six standard positions (about 190M nodes/s), against `Board` move for move on thousands of random-game positions, and by sliding-attack comparison against a slow reference. The search is a PVS negamax with transposition table, quiescence, null move, LMR, killers and history, node limits, an external stop callback and per-depth best-move records; plus an exact forced-mate solver.
- **Puzzle generator** (`puzzle_generator`): plays randomized low-depth self-play games from a small opening book, scans every position, keeps positions where the previous move was a real blunder (or an equal position with a forcing move), then verifies with a deep reliable search (no pruning heuristics) that the solver's move is the only one within a margin at every step of the line, extends the line while it stays unique, and rejects trivial or ambiguous lines. Mate puzzles allow at most a few alternative mates.
- **Theme detection** (`puzzle_themes`): mate in 1-5, back rank mate, smothered mate, fork, pin, skewer, discovered attack, double check, hanging piece, trapped piece, sacrifice, deflection, intermezzo, capturing the defender, quiet move, promotion, underpromotion, advanced pawn, en passant, castling, attacking f2/f7, kingside/queenside attack, equality/advantage/crushing, opening/middlegame/endgame (+ pawn/rook/bishop/knight/queen endgames) and length (one move / short / long / very long).
- **Puzzle bank** (`puzzle_bank`): text file per puzzle (id, FEN before the opponent's move, UCI line, themes, rating, deviation, volatility, plays), selection around your target rating with a window that widens until something matches, recently played puzzles are avoided, less-played puzzles are preferred, per-bucket cap (60 per 100 rating points) keeps the pool balanced.
- **Background generator** (`puzzle_worker`): one low-priority thread that only runs while you are in the Puzzles screens and only when the bank is thin around your target rating (or you picked a theme the bank lacks); it stops by itself when enough puzzles exist and when you leave the screens, and quitting never waits for it.
- **Starter set** in `puzzles/seed_puzzles.txt`, generated with the same code by the new `puzzle_seed` tool (`puzzle_seed <file> <count> [seed] [minutes]`, appends and keeps the buckets balanced).
- Tests: `test_bitboard` (perft, magics, make/unmake + keys, agreement with `Board`, FEN validation, mates, search, stop callback) and `test_puzzle` (Glicko-2, themes, difficulty, serialization, bank, persistence, profile convergence to a hidden skill, session state machine, generator, worker lifecycle, app flow, stats). Both also pass under ASan + UBSan.
- Files: `~/.chess_by_ax82l_puzzle_profile.txt` (rating, statistics, options) and `~/.chess_by_ax82l_puzzle_bank.txt` (puzzles you have generated or rated), both written atomically.

### Fixed (found while testing on a phone):
- **Rating farming.** Replaying the same puzzle used to raise your rating and lower the puzzle's every time (reproduced with an auto-clicker on a theme with one puzzle). Now each puzzle counts once per profile: the result (solved/failed) is stored in the profile (`done=` in the profile file). Meeting it again shows **Solved** in green or **Failed** in red and changes nothing; a solved puzzle can still be replayed for practice, a failed one is locked (position and Solution only) until Reset rating clears the record. `applyAttempt` itself refuses a second count, so no screen can bypass it.
- The picker now prefers puzzles you have not played; already-played ones are shown only when nothing else matches. The "enough puzzles near you" check that decides whether the generator runs counts unplayed puzzles only, so a farmed theme makes the generator produce new ones.
- Using Hint now counts as a failure immediately (it used to count only when you finished the puzzle), so hint-then-exit no longer leaves a free peek.
- "Generate in background" is shown with the same green ON / red OFF as the other options.
- Linking on Termux: removed `unordered_map`/`unordered_set` on strings (they needed a libc++ symbol missing from Termux's runtime).

### Added (generator details):
- Selecting "Generate in background" shows a live panel: state (running / idle / off / waiting), running time, games, positions scanned, candidates, new puzzles found with rate per minute, time since the last find, the rating ranges it is looking for, how many unplayed puzzles are near your target (it needs 40) and the bank size.
- Tests: once-per-puzzle rating (50 replays change nothing), picker preference, locked sessions, hint accounting, a full replay/locking flow through the app layer with persistence, generator report, worker live stats (814 checks in `test_puzzle`).

### Changed:
- The Theme preview now builds its mate-in-1 positions with the bitboard core (`puzzle_showcase`).
- Main menu has a Puzzles entry; `/exit` leaves a puzzle; the help and about texts describe puzzles.

### Removed:
- The old puzzle code: `mate_finder`, `mate_search` and `puzzle_gen` (headers and sources).

## [0.4.0.p8] 2026-10-01

### Added:
- **Promotion picker.** When a pawn is moved to the last rank with the cursor (game and analysis), a small chooser appears below the board: Queen / Rook / Bishop / Knight. Pick with Left/Right + Enter or the letters Q R B N; The choice is mandatory (Esc and Ctrl+C are ignored); to take the move back use Undo, if the game rules allow it. Typing the move as SAN (e.g. `e8=R`) never shows it, since the piece is already explicit. Previously the cursor always promoted to a Queen.

### Fixed:
- **Process safety.** SIGPIPE is ignored (a dead engine no longer kills the app), engine pipes are `O_CLOEXEC` (the second EvE engine no longer inherits the first one's fds), engine stderr goes to /dev/null, and SIGINT/SIGTERM/SIGHUP/SIGQUIT/SIGSEGV/SIGBUS/SIGFPE/SIGILL/SIGABRT restore the terminal before the process dies.
- **Stale engine searches.** Game-end detection now runs before the engine is pumped and also inside `commitMove`. Game end, flag fall, undo, redo and new game abandon any running search; the late `bestmove` is counted and discarded, and a `boardGeneration` check stops an outdated move from being played.
- **Castling ambiguity.** `Move::operator==` now distinguishes castling from a normal king move that shares the same from/to squares. The castling rules themselves (custom Chess960-style placement, rights granted by the user in the editor) are unchanged.
- **Hints and Evaluate no longer block the UI.** They run as pending searches pumped from the main loop with a hard timeout (stop, then give up) and can be cancelled with Esc. `UciEngine::search()` refuses to run unless the engine is Ready and has a hard timeout.
- **Repetition and FEN en passant.** The en-passant square is only part of `positionKey()`/`toFEN()` when a legal en-passant capture exists.
- **Clock.** A move is refused (the mover loses on time) if the mover's flag already fell, so no increment is added after a flag. Undo restores the clock to the moment just before the undone move was made: time already spent on that move is not given back, the increment is taken back.
- **Engine protocol.** Engines get `position fen <start> moves ...` (full history, so they see repetitions), `ucinewgame` on a new game and an `isready`/`readyok` handshake after `setoption`/`ucinewgame` and before `go`.
- **Unplayable engine move** now ends the game ("illegal engine move") instead of leaving the board locked.
- **FEN loading.** `Board::loadFEN` parses into a temporary board and commits only on success, so a failed load never leaves a half-overwritten board. Digits other than 1-8 and unknown piece letters are rejected, with a reason in the message. Nothing else about the position is checked: castling rights, en passant, kings and piece counts stay entirely up to the user.
- `UciEngine::connect` no longer duplicates option specs; `info wdl` is parsed as one field; lower-ranked `multipv` lines are ignored.
- Analysis of a finished game that began from an edited position now replays from that position instead of the standard one.
- Settings are written to a temp file and renamed into place; newlines in values are flattened.

### Changed:
- Move generation uses make/unmake on one scratch board; game screen and analysis cache the legal-move list per `Board::revision()`; mate/stalemate detection uses `Board::hasLegalMoves()`.
- CMake: `chess_core` static library, `-Wall -Wextra`, `-DCHESS_SANITIZE=ON` (ASan + UBSan), and a `tests/` suite (`ctest`). The suite always runs perft for the five standard positions and for pinned custom-castling positions, plus make/unmake FEN round trips for standard and custom castling.
- Engines receive plain `position fen <current>` instead of a move list when the game contains a castling move that is not a standard two-square king move (custom castling), since UCI cannot express it.
## [0.4.0.p7] 2026-09-30

### Added:
- **Time control** for PvP, PvE and EvE (New Game -> Time control). Unlimited (no clock, the old behavior), or Timed with presets Bullet 1+0 / 2+1, Blitz 3+0 / 3+2 / 5+0 / 5+3, Rapid 10+0 / 10+5 / 15+10, or Custom minutes + increment seconds (any number up to 100,000, arrow keys or typed). White and Black can each have a completely different setting. When a clock reaches zero that side loses: "X wins on time". The clock display and all the maths live in the UI (`time_control.hpp/cpp`, `GameClock`); Undo/Redo restore the clock, and it is paused while a hint is being computed.
- Engines in a timed game get `go wtime <ms> btime <ms>` (plus `winc`/`binc` when there is an increment) instead of relying on movetime alone. A slot's Depth / Think time still apply on top as caps. Unlimited keeps the old depth / think-time / `go infinite` behavior.
- **Engine info time source** (Engine Settings, only visible while "Show engine info" is on): Engine time (from the engine's own `info time`), UI time (counted by the UI from search start to finish) or Hybrid (UI keeps counting and re-syncs to every real engine update). Saved per slot.
- **Device detection** (`device_info.hpp/cpp`): logical threads, physical cores (where the OS exposes them) and RAM, shown at the top of Engine Settings. Threads and Hash now show `value  (engine min..device recommendation..engine max)`, e.g. `Hash: 512  (1..12,288..33,554,432)`. Recommendation = all logical threads / 75% of RAM, clamped to the engine's own range. Informational only, nothing is enforced. Large numbers in spin options are shown with thousands separators.
- Editor: **Reset** button (with confirmation) restores the standard starting position.

### Changed:
- Menu cursor is now much clearer in every list: the selected row is bold + reverse video, the other rows are dimmed. Side panels (game/analysis) and the editor palette only dim while they have focus.
- Theme screen title is now just "Theme".
- All explanatory code comments (including those added in phase 6) removed; only the file name and the GPL header remain in each file.
- New Game bar rows now come from one shared list (`modeBarRows`), like Game Rules.
- Version string is now `0.4.0-dev-phase7`.

### Fixed:
- **Board control during the engine's turn.** In EvE the board is locked for the whole game. In PvE it is locked while the engine is thinking. This covers the cursor/keyboard path and typed moves (`processTypedLine` / `parseUserMove`), and also Undo/Redo and Hint while it is the engine's turn.
- Resign in PvE always resigns the human side. Before, pressing Resign while the engine was on move made the engine resign; it is disabled in EvE.
- Editor palette: a piece armed from the palette is now un-armed by pressing Enter on the same palette cell again (Trash behaves the same). Before, only pieces armed from the board could be cancelled this way.

## [0.4.0.p6] 2026-09-29

### Added:
- **Threefold repetition**: new game rule (on by default), toggleable from Game Rules. Detected via `Board::positionKey()` (pieces + side to move + castling rights + en passant, independent of the move counters), tracked across undo/redo.
- **Hints and Undo/Redo are now Game Rules** (PvP/PvE only, on by default). Turning one off removes the matching button from the in-game menu.
- Analysis board is now interactive: select a piece and a destination with the cursor and Enter, exactly like the game screen. Previously the only way to add a move in Analysis was the `/isan` command.
- Analysis evaluations are now cached per ply, so stepping Back and Forward across a position you already evaluated shows the cached result instead of clearing it.
- Analysis gets its own engine slot ("Choose engine" in the Analysis menu), independent of the PvE/EvE engines.
- Per-slot engine settings: Depth, Think time and Show engine info now live inside the engine picker itself (PvE opponent / EvE White / EvE Black / Analysis), and are independent per slot — picking the same engine for two different roles no longer means they share settings.
- `/gm threefold_repetition|hints_enabled|undo_redo_enabled <true|false>`.

### Changed:
- **Large refactor**: `main.cpp` (previously ~1450 lines) split into `game_actions`, `menu_ui`, `settings_overlay`, `game_screen`, `analysis`, `theme_preview`, `ui_prompts` and `engine_slots`, grouped by responsibility. `main.cpp` is now just process setup and the top-level key-dispatch loop.
- The `/` command line now stays open across commands (only Escape/Ctrl+C closes it) instead of closing after every single command.
- Default theme colors: Square (light) `#2A303E`, Square (dark) `#818A9B`.
- The New Game screen no longer shows Depth/Think time/Engine info directly — they moved into the engine picker (see Added).
- Game Rules screen and its key handling now share one list (`gameRulesRows`) instead of computing the row count/order in two separate places.
- Engine option changes (Hash, Threads, ...) now propagate to whichever live session — default, PvE, EvE White/Black, or Analysis — happens to be running that engine, not just the "active" session.

### Fixed:
- **The UI never trusted the engine's move.** `/hint` and `/eval` (and PvE/EvE game moves) now validate the engine's suggested move against the position's real legal moves before using it; an illegal or garbled suggestion is reported and ignored instead of being played or highlighted.
- Removed a dead "Analysis engine: none" block that could never actually render (its trigger flag was never set).

## [0.4.0.p5] 2026-09-28

### Added:
- Per-engine game settings: every engine now has its own Depth, Think time and "Show engine info" toggle, at the top of its Engine Settings screen (Left/Right adjust depth by 1 and think time by 100 ms, Enter types an exact value). Saved per engine in the settings file (`engine_cfg.<id>.depth/time/info`) and pruned when the engine disappears.
- Live ENGINE INFO panel under the board (PvE and EvE): shows engine name, depth, seldepth, evaluation, time, nodes, NPS, hash, plus any other numeric field the engine reports. Numbers are formatted (1,234,567 / 2.4M nps / 45%). Evaluation is always from White's point of view, even for a Black engine. EvE shows one column per engine.
- "Engine info" toggle on the New Game screen for PvE.
- "Stop" button in the game menu (PvE and EvE): stops the engine's search and it plays its best move so far.
- Engine list: pressing Right opens an engine's settings directly (in picker mode Enter selects and Right opens settings).
- Engines are queried automatically at startup and on every rescan, so names and options are ready without opening each engine first. An engine that fails the query is remembered as failed and is not retried on every rescan.
- Analysis has its own best-move highlight state (`analysisHintFrom/To`), separate from in-game hints.

### Changed:
- Depth and Think time on the New Game screen now apply to hints and Evaluate only (labeled "for hints") and are hidden in EvE. Engine moves in PvE/EvE use the engine's own settings.
- With both Depth and Think time at 0, engine moves in a game now search with `go infinite` until you press Stop. Hints and Evaluate keep the 5 second cap so they can't hang.
- Game menu reorganized by mode: Draw is PvP only; Resign is PvP and PvE; Hint is PvP and PvE; Stop is PvE and EvE. EvE now shows Exit even while the game is running.
- Hint highlight stays for 10 seconds (was 3).
- Command line (T) is now handled inside the main loop instead of a blocking read: typing shows live with a `_` cursor, the UI and engines keep updating while you type, and the letter T can be typed inside a command without being intercepted. Enter now closes the command line after submitting.
- Status messages stay visible for 4 seconds instead of vanishing on the next redraw.
- Engine list no longer shows the "(PvE opponent) / (White) / (Black)" tags.
- Help/About text updated: per-engine depth/time and the live engine info panel are listed as existing features; the roadmap now mentions a richer Analysis mode.
- Version string is now `0.4.0-dev-phase5`.

### Fixed:
- Analysis best-move highlight shared its state with in-game hints and used a 1-hour expiry hack. It is now separate and cleared correctly on Back/Forward, Load FEN/SAN and exit from Analysis.
- Screen flicker: a frame identical to the previous one is no longer reprinted (the cache is reset on every key press).
- UCI `info` parsing rewritten: stops at `pv`/`string`/`currline`/`refutation`, skips `multipv`, `currmovenumber`, `lowerbound` and `upperbound` correctly, and keeps all values for the info panel.

## [0.4.0.p4] 2026-09-28

### Added:
- Analysis in-game: side menu with Back / Forward (step through the move history), Evaluate, Load FEN, Load SAN, Exit. Evaluate asks the default engine and shows its name, depth, evaluation and best move, and highlights the best move on the board. Evaluation is always shown from White's point of view.
- `/eval` command (same as the Evaluate button).
- Analysis entry screen from the main menu: Start position / Load FEN / Load SAN moves / Exit (previously it dropped straight into a blank board and FEN/SAN needed typed commands).
- Hints: `/hint` command and a "Hint" button in the game menu, PvP and PvE only. The engine's suggested move lights up in a gold accent color derived from the theme (so it stays readable on any palette), then clears itself after 3 seconds.
- Depth and Think time settings on the New Game screen. 0 = unlimited for that setting, either one can be used alone or both together. Saved between sessions. Applies to PvE/EvE moves, hints and Evaluate.
- `builtin_engine/` folder at the project root with an empty subfolder for every platform: android_arm64, android_armv7, linux_arm64, linux_armv7, linux_riscv64, linux_x86_64, macos, windows_arm64, windows_x86_64. The program creates any missing ones on startup and picks the right one for the device.
- The built-in engine becomes the default engine automatically when nothing else is chosen.
- Help page now lists /eval, /hint, /s and /sendraw.

### Changed:
- Engine discovery now searches subfolders (up to two levels) inside `builtin_engine/<platform>/` and `engines/`, so a layout like `builtin_engine/android_arm64/stockfish/<executable>` works (needed for shipping Stockfish's source for GPLv3). Skips `src`, `scripts`, `wiki`, `tests` and hidden folders, and ignores docs and `.nnue` files.
- Built-in binaries missing the execute permission (typical after unzipping or copying) get `chmod 755` automatically. Only inside `builtin_engine`, only for files over 1 MB with no extension or `.exe`.
- EvE game menu: removed Undo, Redo, Resign, Draw (and Hint) since there is no human player.
- Game Rules screen in EvE: removed "Show legal moves".
- Version string is now `0.4.0-dev-phase4` everywhere (main menu, About).
- When both Depth and Think time are 0, the engine gets a 5 second cap per move instead of searching forever (an unbounded UCI search never returns a move, which would hang the game). A status message says so when you set both to 0.

### Fixed:
- Moves loaded with `/isan` were saved without undo information, which would have corrupted the board on Back.
- The board cursor was never drawn on the Analysis screen.
- Analysis loaded from a finished game had no undo data for its moves.
- Engine option lists queried through the `uci` handshake were forgotten on every rescan; they are now kept.

## [0.4.0.p3] 2026-09-27

### Fixed:
- **Custom castling bug**: king/rook in a non-standard arrangement (e.g. king b1 + rook c1) now castles both pieces correctly — the actual rook is located dynamically (Chess960-style) instead of assuming it's on the standard a/h file. Verified against both the custom case and standard castling, forward and undo.
- **Editor "armed piece" bug**: a piece armed from the generator stays armed for repeated placement until a different piece is picked; a piece picked up from the board places only once.
- **Interface freezing while an engine thinks**: `search()` rebuilt as non-blocking (`startSearch()` + `pollSearch()`), polled every ~30–150ms — the whole UI (cursor, menus, command line) stays responsive during a search instead of hanging for however long it takes.
- **Display corruption (disappearing/overlapping lines)**: an interim per-line diffing renderer assumed one logical line = one terminal row, which broke on any line wider than the terminal (causing soft-wrap and misaligned row positions). Reverted to a full clear + single buffered rewrite every frame, letting the terminal handle wrapping/scrolling itself.
- Engine "thinking" time changed from a hardcoded 1000ms cap to depth 15 — not an artificial restriction, just a placeholder until real time controls exist.

### Changed:
- New Game screen: action items (Play, Game rules, Edit board, ...) now laid out vertically; only the PvP/PvE/EvE row stays horizontal
- About screen: rewritten to reflect current (0.4.0) capabilities accurately, with a real "View Full License" button that loads and displays `license.txt` from disk in full
- Version bumped to 0.4.0 in one place (`version.hpp`), propagates automatically everywhere it's displayed
- **All comments removed from every source file** (license header + `// filename.xxx` line kept), via a string/char-literal-aware stripper — verified it didn't break anything (full regression pass after)
- Removed dead code: `builtin_engine.hpp/.cpp` (an old placeholder random-move engine, fully superseded by the real UCI engine system and unused anywhere)

## [0.4.0.p2] 2026-09-26

### Added:
- New Game screen: "Choose engine" (PvE), "White engine"/"Black engine" (EvE) — opens the same engine list in picker mode
- "Play as: White/Black" toggle for PvE
- Full PvE/EvE gameplay: the engine receives the current position (FEN), returns a move, it gets validated against legal moves and played — checkmate/stalemate/fifty-move detection all work the same as a human move
- EvE plays itself through automatically, no input needed
- Engine disconnect mid-game ends the game as a loss for that side, instead of hanging
- Old engine processes are cleaned up on `/n` (new game) and `/exit`

## [0.4.0.p1] 2026-09-26

### Added:
- Engine discovery: drop any UCI engine executable into the auto-created `engines/` folder; also scans `builtin_engine/<platform>/` with full platform detection (Linux/Android/macOS/Windows × arm64/armv7/x86_64/riscv64)
- Engine Settings screen: builds its UI dynamically from each engine's own `uci` handshake (options, types, defaults, min/max) — nothing hardcoded
- Per-engine option values autosave/autoload, and are pruned automatically if an engine's executable disappears
- Default engine selection
- `/sendraw` — sends a raw line straight to the engine's stdin, returns whatever it sends back completely unmodified
- `/s` rebuilt into a real global overlay (was a dead flag with no effect before) — opens from anywhere except mid-game in PvE/EvE, returns you to exactly where you were
- Disconnect handling: spawn failure, handshake timeout, mid-session crash/quit — all detected and reported, with automatic reconnect on next use

### Fixed:
- Pre-existing bug in `chess_types.hpp`: `//*` instead of `/*` was breaking the license comment block and silently turning the next line into live code

## [0.3.1] - 2026-09-25
### Added
- **`/theme showcoordinates <true|false>`** — the Show Coordinates toggle
  now has a slash-command equivalent, matching every other Theme setting.

### Changed
- **Help rewritten as a full reference** — every slash command (with
  syntax), plus a walkthrough of each screen (navigation, playing,
  Editor, Analysis, Theme, Game Rules).
- **About rewritten to describe the project itself** — what it is, its
  design philosophy (keyboard-first, mathematically-derived theming),
  what you can do with it today, and where it's headed — instead of a
  version-specific changelog-style blurb.
- Removed the repeated one-line control reminders at the bottom of the
  main menu, New Game, Theme, Engine Settings, Game Rules, Help/About,
  the Yes/No confirm dialog, and the Editor's castling-rights screen
  (things like "Arrows to move, Enter to select, Escape to go back").
  Controls are consistent across the whole app and now documented once,
  properly, in Help — repeating them on every screen was just noise.
  Prompts that convey actual state (e.g. "Type a hex color and press
  Enter") were kept.

### Fixed
- **`/gm` was silently missing `fifty_move_rule`** — it accepted
  `show_legal_moves` and `show_all_legal_moves` but had no way to set the
  fifty-move rule from the command line, even though the Game Rules
  *screen* already supported toggling it. `/gm fifty_move_rule <true|false>`
  now works.

## [0.2.2] - 2026-09-23
### Added
- **Save Settings**: the Settings screen now actually does something — Enter
  on "Save Settings" writes the theme to a plain text file in your home
  directory (`~/.chess_by_ax82l_settings.txt`). It's loaded back
  automatically on the next launch, no action needed.
- **Editor: pick up an existing piece from the board itself**, not just
  from the palette — move the cursor onto any piece, press Enter to pick
  it up, move elsewhere, press Enter again to drop it. Placing it back on
  its own square cancels the pick-up.
- **Editor: Save & Play** — a new palette action that starts a game from
  the edited position directly, so you don't have to lose your edits by
  going through Exit.
- **Editor: castling rights** — a small toggle screen (reached from the
  palette) for White/Black kingside/queenside rights. These are raw
  FEN-style permission flags, not tied to a rook literally sitting in a
  corner, so they stay correct even for a hand-edited or Chess960-style
  setup (full Chess960 castling *move generation* is still future work).
- **New game rule split**: `showlegalmoves` is now two independent rules:
  - `show_legal_moves` (default **on**): dots on the legal destinations of
    whichever piece is currently picked up.
  - `show_all_legal_moves` (default off): dots on every legal destination
    for the side to move, even with nothing picked up — this is the old
    pre-0.2.2 "showlegalmoves" behavior, kept under its own name.
- **End-of-game Exit, reachable by cursor**: once a game ends (win, loss,
  draw, resignation), the side panel switches to just New game / Exit —
  no more being stuck until you type `/exit`.
- The eval/depth panel (Analysis engine / Depth / Eval / bar) is now
  hidden entirely until an engine is actually selected — it was always
  showing "none" placeholders before, since no engine import exists yet.
- Color-coded ON/OFF everywhere there's a toggle: green for on, red for
  off — Flip board, Show legal moves, Show all legal moves, and any
  future toggle in the same style.

### Fixed
- **The command line (T) no longer takes over the whole screen.** It now
  renders as a "> " prompt on top of whatever's already showing — the
  board stays fully visible while you type moves or commands — and stays
  open across multiple lines until Escape, exactly as intended in 0.2.1.
- A second bug caught by testing: the Editor's castling-rights screen
  wasn't displaying command results (e.g. `/fen` while inside it produced
  no visible output) because that screen's renderer forgot to print the
  status line. Fixed.

## [0.2.1] - 2026-09-22
### Added
- The cursor now reaches almost everything a command could already do —
  commands remain the fast path once you know the app, the cursor is the
  discoverable one:
  - **Theme screen**: live board preview, arrow-navigable list of Square
    (light/dark), Piece (white/black), and Piece shape. Enter on a color
    opens a small text box to type a hex value; Enter on shape cycles
    normal → letter → blindfold. (`/theme` still works too — both paths
    share the same validation and boundary-enforcement logic.)
  - **Settings screen**: a real cursor-navigable screen, currently just a
    placeholder item since there's nothing to configure yet — the
    structure's ready for whatever gets added later.
  - **Game Rules screen**: reached from New Game's bottom bar, toggles
    Show Legal Moves with Enter instead of a single silent keypress.
  - **Help and About**: full-screen, scrollable with the arrow keys,
    content kept in a separate file (`content_text.hpp`) so it's a one-file
    edit later. A pinned "Exit" sits above the text — scroll up past the
    top to reach it. Scrolling is clamped to the content length. Both pull
    the version number live from `version.hpp`.
  - **In-game action panel**: move the cursor off the board's right edge to
    reach Resign / Draw / New game. Resign and Draw act on whoever's turn
    it currently is.
  - **Editor overhaul**: a real piece-placement tool now, not just FEN
    loading. Move the cursor off the board's bottom edge to reach a
    palette — 12 pieces (White/Black × K Q R B N P), Trash, Clear All,
    and Import FEN. Arm a piece and press Enter on the board to place it
    (rejected if it'd create a second king of the same color, or a pawn on
    the back rank); arm Trash to remove a piece with Enter instead; Clear
    All asks for confirmation first; Import FEN opens the same kind of text
    box as the Theme screen.
- **Persistent command line**: pressing T now keeps the line open across
  multiple commands (each one logged with its result) until Escape closes
  it, instead of closing after a single line.
- **Yes/No confirm dialogs**, arrow/Enter driven, shared between the draw
  offer and the editor's Clear All — `y`/`n` keys still work too as a
  shortcut.
- **Flip board** is now PvP-only and dynamic: instead of a one-time flip,
  turning it on keeps whoever's about to move shown at the bottom,
  flipping automatically every turn.

### Fixed
- A real bug caught by testing: pressing Escape immediately followed by
  another key (no pause) silently swallowed that next key, because the
  arrow-sequence lookahead discarded whatever byte it read if it turned out
  not to be part of an escape sequence. Fixed with a one-byte pushback
  buffer so that byte is never lost.

### Changed
- `/d` (draw) and the in-game Draw panel item both now go through the same
  Yes/No confirm dialog instead of the old "type a bare y or n" flow.

## [0.2.0] - 2026-09-22
### Added
- **Raw-terminal input** (`termios`-based): arrow keys are read directly,
  no Enter needed. Falls back gracefully — the same low-level reader works
  identically whether stdin is a real TTY or a pipe.
- Pressing **T** opens a one-line input for slash commands or a plain SAN
  move (e.g. `e4`); Enter submits, Ctrl+C cancels, backspace edits in place.
- **Nested main menu**, arrow/Enter driven, fixed in place:
  - Root: New Game / Analysis / Theme / Settings / Help / About / Exit
  - New Game → PvP / PvE / EvE mode row, with a contextual bottom bar
    (Game rules, Edit board, Flip board — plus engine placeholders for
    PvE/EvE, not functional yet since no engine import exists)
- **In-game piece cursor**: arrow keys move a cursor around the board,
  Enter picks up a piece (showing only *that* piece's legal destinations)
  and Enter again on a destination commits the move. Cursor/selection are
  drawn as a bracket (`[ ]` / `{ }`) whose color is picked from pure
  black/white — whichever contrasts more against that square's current
  background — so it's always readable without inventing a new theme color.
- `/theme` now covers everything:
  - `/theme s <light-hex> <dark-hex>` — square colors (was the old bare `/theme`)
  - `/theme p <white-hex> <black-hex>` — piece colors, hard-bounded so white
    can never cross into black's half of the lightness spectrum (boundary
    `#7F7F7F` by default) and vice versa; adjustments are reported
  - `/theme p shape <normal|letter|blindfold>` — piece rendering style
  - `/piece` is gone — fully absorbed into `/theme p`
- `/d` (draw) now actually works: offers a draw, then blocks all other
  input until the other side presses a bare `y` or `n`
- `/a` — enters Analysis: blank from the menu, or (only once a game has
  ended) carries the finished game's move list in for review
- `/ifen` (editor/analysis: import a FEN) and `/isan` (analysis: play a
  sequence of SAN moves onto the position) — split out from the old
  overloaded `/fen`/`/san` so each command does exactly one thing
- Editor's `/n` now means "save this position and start playing it"
- Command tables rewritten to match the four-mode spec exactly (MainMenu /
  InGame / InEditor / InAnalysis each expose a different command set)
- Right-hand technical panel next to the board — reserved layout for
  analysis engine name, depth, and an eval bar (UI placeholders only; no
  engine is wired in yet)
- Status line is now always a single line ("White to move", "Check, Black
  to move", "Illegal move", etc.) — no more multi-sentence banners outside
  of `/help`

## [0.1.1] - 2026-09-21
### Added
- Piece coloring via `/piece <white-hex> <black-hex>`, with a hard rule: white
  pieces can never cross into black's half of the lightness spectrum and vice
  versa. The boundary defaults to `#7F7F7F` (middle gray). Pick any hue/
  saturation you want — only the lightness gets nudged back to the correct
  side if you cross the line, and you're told when that happens.
- Split `/fen` and `/e`:
  - `/fen` is now read-only — shows the current position (in-game or editor)
  - `/e <fen-string>` loads a new position into the editor (this used to be
    part of `/fen`; separating them makes each command's job unambiguous)
- `/san` now does double duty depending on where you are:
  - In-game (no arguments): shows the move list, same as before
  - In the editor: `/san e4 e5 Nf3 ...` plays a sequence of SAN moves onto
    the loaded position, stopping and reporting exactly where it fails if a
    move isn't legal
- Editor now gets the same last-move and check highlighting as a live game

### Fixed
- `/exit` chain confirmed and tested end-to-end: closes Settings first if
  open, then leaves Editor/Game back to the Main Menu, then quits the
  program from the Main Menu — verified this exact sequence works from any
  starting point, including stacked cases like Settings-opened-during-a-game
- The farewell message on `/exit` from the Main Menu wasn't actually being
  shown (the program closed before that last frame rendered) — it now prints
  after the terminal screen is restored to normal

## [0.1.0] - 2026-09-21
### Added
- Application state machine: MainMenu / InGame / InEditor / InAnalysis (reserved for future PGN analysis)
- Global Settings overlay (`/s`) — opens from any state, `/exit` closes it and returns you to exactly where you were
- Slash-command router with per-state permissions: `/n`, `/r`, `/d`, `/fen`, `/san`, `/gm`, `/s`, `/exit`, `/theme`, `/help`
- Contextual `/help` — lists only the commands usable in the current state
- Fully derived color/theme system (`color_theme.hpp/.cpp`):
  - `/theme <light-hex> <dark-hex>` sets board colors from any hex code
  - Last-move highlight is mathematically derived from each square's own color (hue shift), so it's never hardcoded and never clashes with a custom theme
  - Check highlight uses an "escape from red" algorithm: the closer the user's chosen color already sits to pure red, the harder it's pulled toward pure red; colors far from red are left closer to the original choice
  - Legal-move indicator color is the midpoint between the derived light/dark highlight colors
  - WCAG-style contrast guard nudges any derived color if it doesn't contrast enough against its background
- Fixed-position terminal rendering using the alternate screen buffer (like vim/htop) — the board no longer scrolls the terminal history on every move
- `/gm showlegalmoves true|false` — highlights legal destination squares with a dot
- Editor mode: `/fen <fen-string>` loads and previews a position
- Move history tracking with `/san` move list and resignation (`/r`) result reporting

## [0.0.0] - 2026-09-21
### Added
- Working PvP terminal chess with full legal move generation
- SAN + coordinate move input
- Unicode board rendering
- IChessEngine interface + placeholder builtin engine

