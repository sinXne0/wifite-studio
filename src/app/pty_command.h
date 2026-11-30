/*
 * SPDX-FileCopyrightText: 2026 sinXne0
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <chrono>
#include <string>
#include <vector>

namespace wifizero {

class PtyCommand {
public:
    PtyCommand();
    ~PtyCommand();

    PtyCommand(const PtyCommand&) = delete;
    PtyCommand& operator=(const PtyCommand&) = delete;

    bool start(const std::vector<std::string>& argv, std::string& error);
    bool write_input(const std::string& input) const;
    void poll();
    void stop();
    void reset();

    bool running() const { return running_; }
    int exit_code() const { return exit_code_; }
    const std::string& output() const { return output_; }
    std::chrono::milliseconds elapsed() const;
    std::string command_line() const { return command_line_; }

private:
    void close_master();
    void reap();

    int master_fd_{-1};
    pid_t child_pid_{-1};
    bool running_{false};
    int exit_code_{-1};
    std::string output_;
    std::string command_line_;
    std::chrono::steady_clock::time_point started_at_{};
    std::chrono::steady_clock::time_point stop_requested_at_{};
    bool term_sent_{false};
    bool kill_sent_{false};
};

std::string strip_ansi(const std::string& input);
std::vector<std::string> tail_lines(const std::string& text, size_t max_lines);

} // namespace wifizero
