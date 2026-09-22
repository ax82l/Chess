# CHANGELOG.md
# Chess by ax82l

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
- Piece coloring via `/piece` (later absorbed into `/theme p` in v0.2.0), bounded to a lightness half
- Split `/fen` (read-only) and `/e` (load into editor)
- `/san` extended to build a move sequence in the editor
- Editor gets the same last-move/check highlighting as a live game
### Fixed
- `/exit` chain verified end-to-end (Settings → mode → menu → quit)
- Farewell message now prints after the terminal screen is restored

## [0.1.0] - 2026-09-21
### Added
- Application state machine: MainMenu / InGame / InEditor / InAnalysis
- Global Settings overlay (`/s`)
- Slash-command router with per-state permissions
- Fully derived color/theme system: last-move highlight, "escape from red"
  check color, legal-move dot color, WCAG contrast guard
- Fixed-position terminal rendering via the alternate screen buffer

## [0.0.0] - 2026-09-21
### Added
- Working PvP terminal chess with full legal move generation
- SAN + coordinate move input
- Unicode board rendering
- IChessEngine interface + placeholder builtin engine
