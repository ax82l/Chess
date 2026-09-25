# CHANGELOG.md
# Chess by ax82l

## [0.3.0] - 2026-09-25
### Added
- **Undo/Redo**: full move-history stack (`HistoryEntry` now carries the
  `UndoInfo` needed to unmake a move in O(1), no replay needed). Undo
  appears in the in-game side panel whenever there's a move to take back
  (reachable by cursor, same as Resign/Draw/New game); Redo appears only
  right after an Undo and disappears the moment a new move is played.
- **Fifty-move rule**: new toggleable Game Rule — when on (default), the
  game is automatically declared a draw once 50 full moves pass with no
  capture or pawn push.
- **Game Rules: Save/Load**, both manual, always — reachable from the
  Game Rules screen. Unlike Settings/Theme, game rules are never
  autosaved and never auto-imported on launch; you decide when they load.
- **Theme: Show coordinates** toggle (rank numbers / file letters around
  the board).
- **Theme: live auto-playing preview** — every 3 seconds, a fresh legal
  position is generated and shown right before its mating move, then
  played out with check/last-move highlighting. The generator first tries
  for a realistic, mid-game-looking position (random self-play + a
  verified forced-mate search); if that doesn't turn one up within its
  tight time budget, it falls back to a fast, always-succeeds bare-king
  skeleton generator — so the preview is occasionally a full, busy board
  and never stalls.
- **New Game: Play button**, reachable from the bottom bar, so you can
  finish adjusting Game Rules / editing the board and start whenever
  you're ready, instead of only via the mode row's Enter shortcut.
- **Analysis: Exit**, reachable by cursor (same panel pattern as
  Game/Editor) — no longer requires typing `/exit`.
- Input handling now supports non-blocking, timeout-based reads (needed
  for the Theme preview's 3-second cycle) alongside the existing
  blocking mode used everywhere else.
- New internal modules: `mate_finder` (fast reverse-constructed mate-in-1
  skeletons), `mate_search` (AND/OR forced-mate search, no evaluation
  function needed), and `puzzle_gen` (random self-play + `mate_search`
  verification) — together power the Theme preview above, and are
  reusable later for a full Puzzles feature once UCI engine import
  exists (a real engine is a far better judge/generator for that than
  these modules were ever meant to be — see Removed).

### Changed
- **Settings/Theme now autosave** on every change — no more manual "Save
  Settings" step. (Game Rules deliberately stay manual — see above.)
- **Settings screen renamed to Engine Settings** and is now an explicit
  placeholder for future engine-related options; `/s` behavior is
  unchanged.
- **Editor: "Save & Play" → "Save"** — saves the edited position and
  returns to the New Game menu instead of immediately starting a game,
  so you can still tweak Game Rules or other settings first. The edited
  position now persists as the template for the next game (via the New
  Game "Play" button or the mode row) instead of being reset every time
  the Editor is reopened.
- `settings_persistence` rewritten around a shared read-merge-write
  scheme so Settings and Game Rules can independently save to the same
  file without clobbering each other's keys.

### Removed
- **Manual "Save Settings"** — replaced by autosave (see Changed).
- A from-scratch Puzzles feature (rating system + background generation
  pool) was built, then deliberately backed out before release: a real
  imported UCI engine will be a much stronger judge/generator for that
  (mate search, eval swings, "only move" detection) than a purpose-built
  module here — that feature is deferred to whenever engine import
  lands, rather than shipped as a weaker placeholder now.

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

