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
#pragma once
#include <string>

namespace chess::input {

enum class Key {
    None, Up, Down, Left, Right, Enter, Escape,
    OpenCommandLine,
    CtrlC,
    Char,
    Timeout,
    Resize
};

struct KeyPress {
    Key key = Key::None;
    char ch = 0;
};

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
    void* savedTermios_ = nullptr;
};

void installTerminalRestoreHandlers();

KeyPress readKey(int timeoutMs = -1, bool textMode = false);

struct LineInput {
    std::string text;
    bool cancelled = false;
};
LineInput readLine();

bool stdinIsTty();

}
