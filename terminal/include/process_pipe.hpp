// process_pipe.hpp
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
#include <optional>

namespace chess {

class ChildProcess {
public:
    ChildProcess() = default;
    ~ChildProcess();
    ChildProcess(const ChildProcess&) = delete;
    ChildProcess& operator=(const ChildProcess&) = delete;

    bool start(const std::string& path);

    bool writeLine(const std::string& line);

    std::optional<std::string> readLine(int timeoutMs = -1);

    bool hasExited();

    void terminate();

    bool isRunning() const { return running_; }
    std::string lastError() const { return lastError_; }

private:
    int pid_ = -1;
    int stdinFd_ = -1;
    int stdoutFd_ = -1;
    bool running_ = false;
    std::string lastError_;
    std::string readBuffer_;

    std::optional<std::string> takeBufferedLine();
};

}
