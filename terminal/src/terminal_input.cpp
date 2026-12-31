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
#include "logger.hpp"
#include <cerrno>
#include <cstdio>
#include <optional>
#include <unistd.h>
#include <termios.h>
#include <poll.h>
#include <cctype>
#include <iostream>
#include <csignal>

namespace chess::input {

namespace {
    termios g_savedTermios;
    volatile sig_atomic_t g_termiosSaved = 0;
    volatile sig_atomic_t g_resized = 0;

    void noteResize(int) { g_resized = 1; }

    void restoreTerminalAndDie(int sig) {
        log::Logger::instance().writeCrashNote(sig);
        if (g_termiosSaved) tcsetattr(STDIN_FILENO, TCSAFLUSH, &g_savedTermios);
        static const char leave[] = "\033[?25h\033[?1049l";
        ssize_t ignored = write(STDOUT_FILENO, leave, sizeof(leave) - 1);
        (void)ignored;
        raise(sig);
    }
}

void installTerminalRestoreHandlers() {
    struct sigaction action {};
    action.sa_handler = restoreTerminalAndDie;
    sigemptyset(&action.sa_mask);
    action.sa_flags = SA_RESETHAND | SA_NODEFER;
    for (int sig : {SIGINT, SIGTERM, SIGHUP, SIGQUIT, SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT}) {
        sigaction(sig, &action, nullptr);
    }
    struct sigaction resize {};
    resize.sa_handler = noteResize;
    sigemptyset(&resize.sa_mask);
    sigaction(SIGWINCH, &resize, nullptr);
}

bool stdinIsTty() {
    return isatty(STDIN_FILENO) != 0;
}

RawModeGuard::RawModeGuard() {
    isTty_ = stdinIsTty();
    if (!isTty_) return;

    termios* orig = new termios();
    if (tcgetattr(STDIN_FILENO, orig) != 0) {
        delete orig;
        isTty_ = false;
        return;
    }
    savedTermios_ = orig;
    g_savedTermios = *orig;
    g_termiosSaved = 1;

    termios raw = *orig;

    raw.c_lflag &= ~(ICANON | ECHO | ISIG);
    raw.c_iflag &= ~(IXON | ICRNL);
    raw.c_cc[VMIN] = 1;
    raw.c_cc[VTIME] = 0;

    if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) == 0) {
        applied_ = true;
    }
}

RawModeGuard::~RawModeGuard() {
    g_termiosSaved = 0;
    if (applied_ && savedTermios_) {
        tcsetattr(STDIN_FILENO, TCSAFLUSH, static_cast<termios*>(savedTermios_));
    }
    delete static_cast<termios*>(savedTermios_);
}

namespace {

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
        ssize_t n;
        do n = read(STDIN_FILENO, &out, 1);
        while (n < 0 && errno == EINTR);
        return n == 1;
    }

    void pushBack(unsigned char c) {
        g_pending = c;
    }
}

KeyPress readKey(int timeoutMs, bool textMode) {
    for (;;) {
        if (g_resized) { g_resized = 0; return {Key::Resize}; }
        if (byteReady(timeoutMs < 0 ? 1000 : timeoutMs)) break;
        if (g_resized) continue;
        if (timeoutMs >= 0) return {Key::Timeout};
    }

    unsigned char c;
    if (!readByte(c)) return {Key::None};

    if (c == 0x03) return {Key::CtrlC};
    if (c == '\r' || c == '\n') return {Key::Enter};
    if (!textMode && (c == 't' || c == 'T')) return {Key::OpenCommandLine};

    if (c == 0x1B) {
        if (!byteReady(50)) return {Key::Escape};
        unsigned char c2;
        if (!readByte(c2)) return {Key::Escape};
        if (c2 != '[' && c2 != 'O') { pushBack(c2); return {Key::Escape}; }

        bool parameters = false;
        unsigned char last = 0;
        while (byteReady(50) && readByte(last)) {
            if (last >= 0x40 && last <= 0x7E) break;
            parameters = true;
        }
        if (!parameters) {
            switch (last) {
                case 'A': return {Key::Up};
                case 'B': return {Key::Down};
                case 'C': return {Key::Right};
                case 'D': return {Key::Left};
                default:  break;
            }
        }
        return {Key::Timeout};
    }

    return {Key::Char, static_cast<char>(c)};
}

LineInput readLine() {
    LineInput result;
    while (true) {
        unsigned char c;
        if (!readByte(c)) { result.cancelled = true; return result; }

        if (c == '\r' || c == '\n') {
            std::cout << "\n" << std::flush;
            return result;
        }
        if (c == 0x03) {
            std::cout << "\n" << std::flush;
            result.text.clear();
            result.cancelled = true;
            return result;
        }
        if (c == 0x1B) {
            if (byteReady(50)) {
                unsigned char c2;
                if (readByte(c2)) {
                    if (c2 == '[' || c2 == 'O') {
                        unsigned char last = 0;
                        while (byteReady(50) && readByte(last) && (last < 0x40 || last > 0x7E)) {}
                    } else {
                        pushBack(c2);
                    }
                }
            }
            std::cout << "\n" << std::flush;
            result.cancelled = true;
            return result;
        }
        if (c == 0x7F || c == 0x08) {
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

}
