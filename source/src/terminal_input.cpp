// terminal_input.cpp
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
#include "terminal_input.hpp"
#include <cstdio>
#include <optional>
#include <unistd.h>
#include <termios.h>
#include <poll.h>
#include <cctype>
#include <iostream>

namespace chess::input {

bool stdinIsTty() {
    return isatty(STDIN_FILENO) != 0;
}

RawModeGuard::RawModeGuard() {
    isTty_ = stdinIsTty();
    if (!isTty_) return; // nothing to do when input is piped/redirected

    termios* orig = new termios();
    if (tcgetattr(STDIN_FILENO, orig) != 0) {
        delete orig;
        isTty_ = false;
        return;
    }
    savedTermios_ = orig;

    termios raw = *orig;
    // Non-canonical (no line buffering), no local echo (we echo manually
    // when needed, e.g. in readLine), and ISIG off so Ctrl+C arrives
    // as a plain byte (0x03) instead of killing the process — that lets us
    // shut down cleanly through normal RAII instead of an abrupt SIGINT.
    raw.c_lflag &= ~(ICANON | ECHO | ISIG);
    raw.c_iflag &= ~(IXON | ICRNL);
    raw.c_cc[VMIN] = 1;
    raw.c_cc[VTIME] = 0;

    if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) == 0) {
        applied_ = true;
    }
}

RawModeGuard::~RawModeGuard() {
    if (applied_ && savedTermios_) {
        tcsetattr(STDIN_FILENO, TCSAFLUSH, static_cast<termios*>(savedTermios_));
    }
    delete static_cast<termios*>(savedTermios_);
}

namespace {
    // A one-byte pushback buffer: when ESC-disambiguation reads a byte that
    // turns out NOT to be part of an escape sequence, that byte must not be
    // lost — it's whatever the user typed next. Without this, a fast ESC
    // immediately followed by another keypress would silently eat that
    // keypress (this was caught by testing: ESC directly followed by 't'
    // dropped the 't' entirely).
    std::optional<unsigned char> g_pending;

    bool byteReady(int timeoutMs) {
        if (g_pending.has_value()) return true;
        pollfd pfd{STDIN_FILENO, POLLIN, 0};
        return poll(&pfd, 1, timeoutMs) > 0;
    }

    bool readByte(unsigned char& out) {
        if (g_pending.has_value()) {
            out = *g_pending;
            g_pending.reset();
            return true;
        }
        return read(STDIN_FILENO, &out, 1) == 1;
    }

    void pushBack(unsigned char c) {
        g_pending = c;
    }
}

KeyPress readKey(int timeoutMs) {
    if (timeoutMs >= 0 && !byteReady(timeoutMs)) return {Key::Timeout};

    unsigned char c;
    if (!readByte(c)) return {Key::None};

    if (c == 0x03) return {Key::CtrlC};
    if (c == '\r' || c == '\n') return {Key::Enter};
    if (c == 't' || c == 'T') return {Key::OpenCommandLine};

    if (c == 0x1B) { // ESC — could be a lone Escape or the start of an arrow sequence
        if (!byteReady(50)) return {Key::Escape};
        unsigned char c2;
        if (!readByte(c2)) return {Key::Escape};
        if (c2 != '[') { pushBack(c2); return {Key::Escape}; }

        if (!byteReady(50)) return {Key::Escape};
        unsigned char c3;
        if (!readByte(c3)) return {Key::Escape};

        switch (c3) {
            case 'A': return {Key::Up};
            case 'B': return {Key::Down};
            case 'C': return {Key::Right};
            case 'D': return {Key::Left};
            default:  return {Key::Escape};
        }
    }

    return {Key::Char, static_cast<char>(c)};
}

LineInput readLine() {
    LineInput result;
    while (true) {
        unsigned char c;
        if (!readByte(c)) { result.cancelled = true; return result; } // EOF

        if (c == '\r' || c == '\n') {
            std::cout << "\n" << std::flush;
            return result;
        }
        if (c == 0x03) { // Ctrl+C cancels
            std::cout << "\n" << std::flush;
            result.text.clear();
            result.cancelled = true;
            return result;
        }
        if (c == 0x1B) { // Escape cancels; swallow a possible arrow sequence first
            if (byteReady(50)) {
                unsigned char c2;
                if (readByte(c2)) {
                    if (c2 == '[' && byteReady(50)) {
                        unsigned char c3;
                        readByte(c3); // part of the arrow sequence; safe to discard
                    } else if (c2 != '[') {
                        pushBack(c2);
                    }
                }
            }
            std::cout << "\n" << std::flush;
            result.cancelled = true;
            return result;
        }
        if (c == 0x7F || c == 0x08) { // backspace
            if (!result.text.empty()) {
                result.text.pop_back();
                std::cout << "\b \b" << std::flush;
            }
            continue;
        }
        if (isprint(static_cast<unsigned char>(c))) {
            result.text += static_cast<char>(c);
            std::cout << c << std::flush;
        }
    }
}

} // namespace chess::input
