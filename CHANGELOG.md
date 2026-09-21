# CHANGELOG.md
# Chess by ax82l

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
- Slash-command router with per-state permissions
- Contextual `/help` — lists only the commands usable in the current state
- Fully derived color/theme system (`color_theme.hpp/.cpp`):
  - `/theme <light-hex> <dark-hex>` sets board colors from any hex code
  - Last-move highlight is mathematically derived from each square's own color (hue shift)
  - Check highlight uses an "escape from red" algorithm
  - Legal-move indicator color is the midpoint between the derived light/dark highlight colors
  - WCAG-style contrast guard nudges any derived color if it doesn't contrast enough against its background
- Fixed-position terminal rendering using the alternate screen buffer (like vim/htop)
- `/gm showlegalmoves true|false`
- Move history tracking with `/san` move list and resignation (`/r`) result reporting

## [0.0.0] - 2026-09-21
### Added
- Working PvP terminal chess with full legal move generation
- SAN + coordinate move input
- Unicode board rendering
- IChessEngine interface + placeholder builtin engine
