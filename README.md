# Chess — Terminal Chess Platform

A chess platform for the terminal and for Android, sharing one game core written in C++17.

Copyright (C) 2026 ax82l

## Features

- **Play:** PvP, PvE and EvE, with optional clocks and increments.
- **Engines:** any UCI engine, with per-engine options. The Android app ships with Stockfish 19.
- **Analysis:** evaluation, best move, and loading positions from FEN or SAN.
- **Puzzles:** rated puzzles with themes, difficulty levels and background generation.
- **Board editor and themes:** custom positions, custom castling rights, colors and piece shapes.

## Terminal version

On Termux:

```
pkg install clang cmake make
cmake -S terminal -B build
cmake --build build -j4
./build/chess_tui
```

On Linux, install a C++17 compiler and CMake, then run the last three commands.

Run the tests with `ctest --test-dir build --output-on-failure`.

To add an engine, put its binary in the `builtin_engine/` folder that matches your platform
(for example `builtin_engine/android_arm64/`).

Type `/help` inside the program to see the commands.

## Android version

Requires an arm64 phone with Android 8 or newer.

The APK is built by GitHub Actions (`.github/workflows/chess.yml`): open the **Actions** tab, pick the latest run
and download the `chess-apk` artifact.

Other engines can be used too: apps that provide engines through the Open Exchange interface, or a binary
file run with root access.

### Release signing (do this once)

A release key lets a new version install over the old one without losing data.

1. Create the key and keep a private backup of it (on Termux: `pkg install openjdk-17`):
   `keytool -genkeypair -keystore release.jks -alias chess -keyalg RSA -keysize 4096 -validity 10000`
2. Convert it to text: `base64 -w0 release.jks`
3. In the repository open Settings, Secrets and variables, Actions, and add `KEYSTORE_BASE64`,
   `KEYSTORE_PASSWORD`, `KEY_ALIAS` (`chess`) and `KEY_PASSWORD`.

Never commit `release.jks`. Without these secrets the APK is signed with a temporary key.

## Developer mode

Off by default. Turn it on inside the program with `/debug` (and `/loglevel`, `/log`), or start the terminal version with:

```
chess_tui --debug                  # side panel + log at level info
chess_tui --log-level=trace        # log every engine line, no panel
chess_tui --log-file=/tmp/chess.log
```

The terminal log is written to `~/.chess_by_ax82l_debug.log` (rotated to `.log.1` at 1 MB).
See [CHANGELOG.md](CHANGELOG.md) for what is recorded at each level.

## Project layout

| Folder | Contents |
| --- | --- |
| `core/` | Game rules, clocks, puzzles and search, shared by both versions |
| `terminal/` | Terminal interface and tests |
| `android/` | Android app |
| `engines/` | Stockfish build script for Android |
| `puzzles/` | Starter puzzle set |

## License

This program is free software, licensed under the **GNU General Public License, version 3 or (at your option) any later version**.

You are free to use, study, modify and share it, as long as:

- the copyright notice (`Copyright (C) 2026 ax82l`) and the license text are kept with every copy or substantial portion of the code, and
- any modified version you distribute is released under the same license, with its source code available.

The full license text is in the [LICENSE](LICENSE) file. The program also shows it: About → View Full License in the terminal, and the About screen on Android.

This program comes with ABSOLUTELY NO WARRANTY.

The Android APK includes Stockfish 19, also licensed under GPL-3.0. Its exact source is tag `sf_19` of
https://github.com/official-stockfish/Stockfish, built by `engines/stockfish/build.sh`.

## Signature

<!-- ====== EDIT HERE: replace the lines below with your own signature ====== -->

**Made by:** YOUR NAME  
**Contact:** YOUR LINK OR EMAIL

<!-- ====== END OF SIGNATURE ====== -->
