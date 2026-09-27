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
// A child process wired up with pipes on stdin/stdout (stderr is left
// inherited so a misbehaving engine's crash output still lands somewhere
// visible). POSIX only (fork/exec/pipe/poll) — this matches the rest of
// the app, which is already termios-based and doesn't build on Windows;
// a Windows backend would need its own implementation of this same class
// alongside a real Windows console-input path in terminal_input.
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

    // Launches `path` with no arguments. Returns false (and sets
    // lastError()) if the executable doesn't exist, isn't executable, or
    // fork/exec fails outright.
    bool start(const std::string& path);

    // Writes one line to the child's stdin (a trailing '\n' is appended).
    // Returns false if the pipe is already broken (child gone).
    bool writeLine(const std::string& line);

    // Blocks until one full line of output is available, the child exits
    // with nothing left buffered, or `timeoutMs` elapses (-1 = wait
    // forever). Returns nullopt on timeout or a clean end-of-output.
    std::optional<std::string> readLine(int timeoutMs = -1);

    // Non-blocking: reaps the child if it has exited (updates running_).
    bool hasExited();

    // Asks the child to exit (SIGTERM), then kills it (SIGKILL) if it's
    // still around after a short grace period. Safe to call more than once.
    void terminate();

    bool isRunning() const { return running_; }
    std::string lastError() const { return lastError_; }

private:
    int pid_ = -1;
    int stdinFd_ = -1;
    int stdoutFd_ = -1;
    bool running_ = false;
    std::string lastError_;
    std::string readBuffer_; // bytes read but not yet split into a full line

    std::optional<std::string> takeBufferedLine();
};

} // namespace chess
