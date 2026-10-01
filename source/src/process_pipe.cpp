// process_pipe.cpp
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
#include "process_pipe.hpp"
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/wait.h>
#include <cerrno>
#include <cstring>
#include <array>
#include <ctime>

namespace chess {

namespace {
    bool makeCloexecPipe(int fds[2]) {
        if (pipe(fds) != 0) return false;
        for (int i = 0; i < 2; i++) {
            int flags = fcntl(fds[i], F_GETFD, 0);
            if (flags < 0 || fcntl(fds[i], F_SETFD, flags | FD_CLOEXEC) != 0) {
                close(fds[0]); close(fds[1]);
                return false;
            }
        }
        return true;
    }

    void ignoreSigpipe() {
        static bool done = false;
        if (done) return;
        done = true;
        struct sigaction action {};
        action.sa_handler = SIG_IGN;
        sigemptyset(&action.sa_mask);
        sigaction(SIGPIPE, &action, nullptr);
    }
}

ChildProcess::~ChildProcess() { terminate(); }

bool ChildProcess::start(const std::string& path) {
    ignoreSigpipe();
    int inPipe[2];
    int outPipe[2];
    if (!makeCloexecPipe(inPipe)) {
        lastError_ = "Couldn't create pipes.";
        return false;
    }
    if (!makeCloexecPipe(outPipe)) {
        close(inPipe[0]); close(inPipe[1]);
        lastError_ = "Couldn't create pipes.";
        return false;
    }

    pid_t pid = fork();
    if (pid < 0) {
        lastError_ = "fork() failed.";
        close(inPipe[0]); close(inPipe[1]);
        close(outPipe[0]); close(outPipe[1]);
        return false;
    }

    if (pid == 0) {

        dup2(inPipe[0], STDIN_FILENO);
        dup2(outPipe[1], STDOUT_FILENO);
        int devNull = open("/dev/null", O_WRONLY);
        if (devNull >= 0) {
            dup2(devNull, STDERR_FILENO);
            if (devNull > STDERR_FILENO) close(devNull);
        }
        close(inPipe[0]); close(inPipe[1]);
        close(outPipe[0]); close(outPipe[1]);
        execl(path.c_str(), path.c_str(), (char*)nullptr);
        _exit(127);
    }

    close(inPipe[0]);
    close(outPipe[1]);
    stdinFd_ = inPipe[1];
    stdoutFd_ = outPipe[0];

    int flags = fcntl(stdoutFd_, F_GETFL, 0);
    fcntl(stdoutFd_, F_SETFL, flags | O_NONBLOCK);

    pid_ = pid;
    running_ = true;
    return true;
}

bool ChildProcess::writeLine(const std::string& line) {
    if (!running_ || stdinFd_ < 0) return false;
    std::string withNewline = line + "\n";
    size_t total = 0;
    while (total < withNewline.size()) {
        ssize_t n = write(stdinFd_, withNewline.data() + total, withNewline.size() - total);
        if (n < 0) {
            if (errno == EINTR) continue;
            lastError_ = "Write to engine failed (broken pipe?).";
            hasExited();
            return false;
        }
        total += static_cast<size_t>(n);
    }
    return true;
}

std::optional<std::string> ChildProcess::takeBufferedLine() {
    auto pos = readBuffer_.find('\n');
    if (pos == std::string::npos) return std::nullopt;
    std::string line = readBuffer_.substr(0, pos);
    if (!line.empty() && line.back() == '\r') line.pop_back();
    readBuffer_.erase(0, pos + 1);
    return line;
}

std::optional<std::string> ChildProcess::readLine(int timeoutMs) {
    if (auto buffered = takeBufferedLine()) return buffered;
    if (stdoutFd_ < 0) return std::nullopt;

    std::array<char, 4096> chunk;
    for (;;) {
        struct pollfd pfd { stdoutFd_, POLLIN, 0 };
        int rc = poll(&pfd, 1, timeoutMs);
        if (rc < 0) {
            if (errno == EINTR) continue;
            return std::nullopt;
        }
        if (rc == 0) return std::nullopt;

        ssize_t n = read(stdoutFd_, chunk.data(), chunk.size());
        if (n > 0) {
            readBuffer_.append(chunk.data(), static_cast<size_t>(n));
            if (auto line = takeBufferedLine()) return line;
            continue;
        }
        if (n == 0) {

            hasExited();
            if (!readBuffer_.empty()) {
                std::string rest = readBuffer_;
                readBuffer_.clear();
                return rest;
            }
            return std::nullopt;
        }
        if (errno == EAGAIN || errno == EWOULDBLOCK) continue;
        if (errno == EINTR) continue;
        return std::nullopt;
    }
}

bool ChildProcess::hasExited() {
    if (!running_ || pid_ < 0) return true;
    int status = 0;
    pid_t r = waitpid(pid_, &status, WNOHANG);
    if (r == pid_) {
        running_ = false;
        return true;
    }
    return false;
}

void ChildProcess::terminate() {
    if (!running_ || pid_ < 0) {
        if (stdinFd_ >= 0) { close(stdinFd_); stdinFd_ = -1; }
        if (stdoutFd_ >= 0) { close(stdoutFd_); stdoutFd_ = -1; }
        return;
    }
    kill(pid_, SIGTERM);
    for (int i = 0; i < 20; i++) {
        if (hasExited()) break;
        struct timespec ts { 0, 10'000'000 };
        nanosleep(&ts, nullptr);
    }
    if (running_) {
        kill(pid_, SIGKILL);
        int status = 0;
        waitpid(pid_, &status, 0);
        running_ = false;
    }
    if (stdinFd_ >= 0) { close(stdinFd_); stdinFd_ = -1; }
    if (stdoutFd_ >= 0) { close(stdoutFd_); stdoutFd_ = -1; }
}

}
