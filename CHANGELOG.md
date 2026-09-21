# CHANGELOG.md
# Chess by ax82l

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
