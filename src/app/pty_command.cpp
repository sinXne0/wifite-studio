/*
 * SPDX-FileCopyrightText: 2026 sinXne0
 *
 * SPDX-License-Identifier: MIT
 */

#include "pty_command.h"

#include "wifite_config.h"

#include <cerrno>
#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <pty.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <array>

namespace wifizero {
namespace {

constexpr size_t kMaxOutputBytes = 32 * 1024;
constexpr auto kTerminateDelay = std::chrono::milliseconds(900);
constexpr auto kKillDelay = std::chrono::milliseconds(2200);

void set_nonblocking(int fd) {
    const int flags = fcntl(fd, F_GETFL, 0);
    if (flags >= 0) {
        fcntl(fd, F_SETFL, flags | O_NONBLOCK);
    }
}

bool is_ansi_sequence(const std::string& text, size_t pos, size_t& length) {
    if (pos + 1 >= text.size() || text[pos] != '\033') {
        return false;
    }

    const char next = text[pos + 1];
    if (next == '[') {
        size_t index = pos + 2;
        while (index < text.size()) {
            const char c = text[index++];
            if (c >= '@' && c <= '~') {
                length = index - pos;
                return true;
            }
        }
        length = text.size() - pos;
        return true;
    }

    if (next == ']' || next == 'P' || next == 'X' || next == '^' || next == '_') {
        const char terminator = next == ']' ? '\a' : '\034';
        const size_t found = text.find(terminator, pos + 2);
        if (found == std::string::npos) {
            length = text.size() - pos;
        } else {
            length = found + 1 - pos;
        }
        return true;
    }

    length = 2;
    return true;
}

} // namespace

PtyCommand::PtyCommand() = default;

PtyCommand::~PtyCommand() {
    if (running_) {
        stop();
        for (int i = 0; i < 12 && running_; ++i) {
            poll();
        }
    }
    if (child_pid_ > 0) {
        int status = 0;
        const pid_t result = waitpid(child_pid_, &status, WNOHANG);
        if (result == 0) {
            kill(-child_pid_, SIGKILL);
            kill(child_pid_, SIGKILL);
            waitpid(child_pid_, &status, 0);
        }
    }
    close_master();
}

bool PtyCommand::start(const std::vector<std::string>& argv, std::string& error) {
    if (running_ || argv.empty()) {
        error = "A command is already running or the command is empty";
        return false;
    }

    reset();
    command_line_ = join_argv(argv);

    struct winsize window {};
    window.ws_row = 24;
    window.ws_col = 100;

    std::vector<char*> raw_argv;
    raw_argv.reserve(argv.size() + 1);
    for (const auto& arg : argv) {
        raw_argv.push_back(const_cast<char*>(arg.c_str()));
    }
    raw_argv.push_back(nullptr);

    const pid_t pid = forkpty(&master_fd_, nullptr, nullptr, &window);
    if (pid < 0) {
        error = std::string("forkpty failed: ") + std::strerror(errno);
        master_fd_ = -1;
        return false;
    }

    if (pid == 0) {
        setenv("TERM", "xterm", 1);
        setenv("LC_ALL", "C", 1);
        setenv("LANG", "C", 1);
        execvp(raw_argv[0], raw_argv.data());
        std::fprintf(stderr, "cannot start %s: %s\r\n", raw_argv[0], std::strerror(errno));
        _exit(127);
    }

    child_pid_ = pid;
    running_ = true;
    exit_code_ = -1;
    started_at_ = std::chrono::steady_clock::now();
    set_nonblocking(master_fd_);
    return true;
}

bool PtyCommand::write_input(const std::string& input) const {
    if (master_fd_ < 0 || input.empty()) {
        return false;
    }
    size_t written = 0;
    while (written < input.size()) {
        const ssize_t count =
            write(master_fd_, input.data() + written, input.size() - written);
        if (count > 0) {
            written += static_cast<size_t>(count);
            continue;
        }
        if (count < 0 && errno == EINTR) {
            continue;
        }
        return false;
    }
    return true;
}

void PtyCommand::poll() {
    if (master_fd_ >= 0) {
        std::array<char, 4096> buffer{};
        while (true) {
            const ssize_t bytes = read(master_fd_, buffer.data(), buffer.size());
            if (bytes > 0) {
                output_.append(buffer.data(), static_cast<size_t>(bytes));
                if (output_.size() > kMaxOutputBytes) {
                    output_.erase(0, output_.size() - kMaxOutputBytes);
                }
                continue;
            }
            if (bytes == 0) {
                close_master();
                break;
            }
            if (errno == EINTR) {
                continue;
            }
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                break;
            }
            if (errno == EIO) {
                close_master();
            }
            break;
        }
    }

    if (running_) {
        if (stop_requested_at_ != std::chrono::steady_clock::time_point{}) {
            const auto now = std::chrono::steady_clock::now();
            if (!term_sent_ && now - stop_requested_at_ >= kTerminateDelay) {
                term_sent_ = true;
                kill(-child_pid_, SIGTERM);
                kill(child_pid_, SIGTERM);
            }
            if (!kill_sent_ && now - stop_requested_at_ >= kKillDelay) {
                kill_sent_ = true;
                kill(-child_pid_, SIGKILL);
                kill(child_pid_, SIGKILL);
            }
        }
        reap();
    }
}

void PtyCommand::stop() {
    if (!running_ || child_pid_ <= 0) {
        return;
    }
    if (master_fd_ >= 0) {
        const char interrupt = 0x03;
        const ssize_t written = write(master_fd_, &interrupt, 1);
        (void)written;
    }
    if (stop_requested_at_ == std::chrono::steady_clock::time_point{}) {
        stop_requested_at_ = std::chrono::steady_clock::now();
    }
}

void PtyCommand::reset() {
    close_master();
    if (child_pid_ > 0) {
        int status = 0;
        const pid_t result = waitpid(child_pid_, &status, WNOHANG);
        if (result == 0) {
            kill(-child_pid_, SIGKILL);
            kill(child_pid_, SIGKILL);
            waitpid(child_pid_, &status, 0);
        }
        child_pid_ = -1;
    }
    running_ = false;
    exit_code_ = -1;
    output_.clear();
    command_line_.clear();
    started_at_ = std::chrono::steady_clock::time_point{};
    stop_requested_at_ = std::chrono::steady_clock::time_point{};
    term_sent_ = false;
    kill_sent_ = false;
}

std::chrono::milliseconds PtyCommand::elapsed() const {
    if (!running_ && exit_code_ == -1) {
        return std::chrono::milliseconds(0);
    }
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - started_at_);
}

void PtyCommand::close_master() {
    if (master_fd_ >= 0) {
        close(master_fd_);
        master_fd_ = -1;
    }
}

void PtyCommand::reap() {
    int status = 0;
    const pid_t result = waitpid(child_pid_, &status, WNOHANG);
    if (result == child_pid_) {
        running_ = false;
        if (WIFEXITED(status)) {
            exit_code_ = WEXITSTATUS(status);
        } else if (WIFSIGNALED(status)) {
            exit_code_ = 128 + WTERMSIG(status);
        } else {
            exit_code_ = -1;
        }
    } else if (result < 0 && errno == ECHILD) {
        running_ = false;
    }
}

std::string strip_ansi(const std::string& input) {
    std::string result;
    result.reserve(input.size());
    for (size_t i = 0; i < input.size();) {
        size_t sequence_length = 0;
        if (is_ansi_sequence(input, i, sequence_length)) {
            i += sequence_length;
            continue;
        }
        const char c = input[i++];
        if (c != '\r') {
            result.push_back(c);
        }
    }
    return result;
}

std::vector<std::string> tail_lines(const std::string& text, size_t max_lines) {
    std::vector<std::string> lines;
    const std::string clean = strip_ansi(text);
    size_t line_start = 0;
    while (line_start <= clean.size()) {
        const size_t newline = clean.find('\n', line_start);
        const size_t line_end = newline == std::string::npos ? clean.size() : newline;
        std::string line = clean.substr(line_start, line_end - line_start);
        while (!line.empty() && (line.back() == ' ' || line.back() == '\t')) {
            line.pop_back();
        }
        if (!line.empty()) {
            lines.push_back(std::move(line));
        }
        if (newline == std::string::npos) {
            break;
        }
        line_start = newline + 1;
    }

    if (lines.size() <= max_lines) {
        return lines;
    }
    return std::vector<std::string>(lines.end() - static_cast<std::ptrdiff_t>(max_lines), lines.end());
}

} // namespace wifizero
