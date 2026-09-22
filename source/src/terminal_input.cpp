// terminal_input.cpp
// Chess by ax82l
#include "terminal_input.hpp"
#include <cstdio>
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
    // when needed, e.g. in readCommandLine), and ISIG off so Ctrl+C arrives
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
    // Waits up to `timeoutMs` for a byte to become available, returns true
    // if one is ready to read. Used to disambiguate a lone ESC keypress
    // from the start of an arrow-key escape sequence (ESC [ A/B/C/D).
    bool byteReady(int timeoutMs) {
        pollfd pfd{STDIN_FILENO, POLLIN, 0};
        return poll(&pfd, 1, timeoutMs) > 0;
    }

    bool readByte(unsigned char& out) {
        return read(STDIN_FILENO, &out, 1) == 1;
    }
}

KeyPress readKey() {
    unsigned char c;
    if (!readByte(c)) return {Key::None};

    if (c == 0x03) return {Key::CtrlC};
    if (c == '\r' || c == '\n') return {Key::Enter};
    if (c == 't' || c == 'T') return {Key::OpenCommandLine};

    if (c == 0x1B) { // ESC — could be a lone Escape or the start of an arrow sequence
        if (!byteReady(50)) return {Key::Escape};
        unsigned char c2;
        if (!readByte(c2) || c2 != '[') return {Key::Escape};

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

std::string readCommandLine() {
    std::string line;
    while (true) {
        unsigned char c;
        if (!readByte(c)) continue;

        if (c == '\r' || c == '\n') {
            std::cout << "\n" << std::flush;
            break;
        }
        if (c == 0x03) { // Ctrl+C cancels the command line
            line.clear();
            std::cout << "\n" << std::flush;
            break;
        }
        if (c == 0x7F || c == 0x08) { // backspace (DEL or BS depending on terminal)
            if (!line.empty()) {
                line.pop_back();
                std::cout << "\b \b" << std::flush;
            }
            continue;
        }
        if (isprint(static_cast<unsigned char>(c))) {
            line += static_cast<char>(c);
            std::cout << c << std::flush;
        }
    }
    return line;
}

} // namespace chess::input
