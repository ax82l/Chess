// terminal_input.hpp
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
// Reads single keypresses from the terminal without waiting for Enter, so
// arrow keys can drive menu/board navigation directly. Falls back to
// ordinary line input automatically when stdin isn't a real TTY (e.g. when
// piping input for testing) so the rest of the app doesn't need to care.
#pragma once
#include <string>

namespace chess::input {

enum class Key {
    None, Up, Down, Left, Right, Enter, Escape,
    OpenCommandLine, // the 't' key
    CtrlC,
    Char,            // any other printable character (rarely needed)
    Timeout          // readKey(timeoutMs) returns this when no key arrived in time
};

struct KeyPress {
    Key key = Key::None;
    char ch = 0; // populated when key == Key::Char
};

// RAII guard: puts the terminal into raw (non-canonical, non-echo) mode on
// construction and restores the original settings on destruction — even on
// early exit. No-op (safe) if stdin isn't a TTY.
class RawModeGuard {
public:
    RawModeGuard();
    ~RawModeGuard();
    RawModeGuard(const RawModeGuard&) = delete;
    RawModeGuard& operator=(const RawModeGuard&) = delete;

    bool isTty() const { return isTty_; }

private:
    bool isTty_ = false;
    bool applied_ = false;
    void* savedTermios_ = nullptr; // opaque to avoid pulling <termios.h> into every includer
};

// Blocks until one logical keypress is available and returns it (when
// timeoutMs < 0, the default) — or, when timeoutMs >= 0, waits at most that
// many milliseconds and returns Key::Timeout if nothing arrived. Understands
// arrow-key escape sequences (ESC [ A/B/C/D). Ctrl+C returns Key::CtrlC
// instead of killing the process (ISIG is disabled in raw mode) so normal
// RAII cleanup (restoring the terminal) still runs.
KeyPress readKey(int timeoutMs = -1);

// Reads a full line of manually-echoed text, terminated by Enter.
// Backspace edits in place. Ctrl+C or Escape cancels (returns
// cancelled=true); on cancel, any partial arrow-key escape sequence is
// safely consumed so it doesn't leak into the next read.
struct LineInput {
    std::string text;
    bool cancelled = false;
};
LineInput readLine();

// True if stdin is a real interactive terminal. When false, the caller
// should fall back to plain std::getline-based input (used automatically
// by RawModeGuard, but exposed here too for callers that want to branch).
bool stdinIsTty();

} // namespace chess::input
