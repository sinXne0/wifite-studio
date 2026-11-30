/*
 * SPDX-FileCopyrightText: 2026 sinXne0
 *
 * SPDX-License-Identifier: MIT
 */

#include "target_scan.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <set>

namespace wifizero {
namespace {

std::string trim(const std::string& value) {
    size_t first = 0;
    while (first < value.size() && std::isspace(static_cast<unsigned char>(value[first]))) {
        ++first;
    }
    size_t last = value.size();
    while (last > first && std::isspace(static_cast<unsigned char>(value[last - 1]))) {
        --last;
    }
    return value.substr(first, last - first);
}

int parse_int(const std::string& value) {
    try {
        size_t consumed = 0;
        const int result = std::stoi(value, &consumed);
        return consumed == value.size() ? result : 0;
    } catch (...) {
        return 0;
    }
}

bool split_nmcli_line(const std::string& line,
                      std::string& ssid,
                      std::string& bssid,
                      std::string& channel,
                      std::string& signal,
                      std::string& security) {
    std::array<size_t, 4> separators{};
    size_t remaining = 4;
    size_t position = line.size();
    while (remaining > 0) {
        if (position == 0) {
            return false;
        }
        position = line.rfind(':', position - 1);
        if (position == std::string::npos) {
            return false;
        }
        separators[--remaining] = position;
    }

    ssid = trim(line.substr(0, separators[0]));
    bssid = trim(line.substr(separators[0] + 1, separators[1] - separators[0] - 1));
    channel = trim(line.substr(separators[1] + 1, separators[2] - separators[1] - 1));
    signal = trim(line.substr(separators[2] + 1, separators[3] - separators[2] - 1));
    security = trim(line.substr(separators[3] + 1));
    return !bssid.empty();
}

} // namespace

std::vector<Target> parse_nmcli_targets(const std::string& output) {
    std::vector<Target> targets;
    std::set<std::string> seen;

    size_t line_start = 0;
    while (line_start <= output.size()) {
        const size_t newline = output.find('\n', line_start);
        const size_t line_end = newline == std::string::npos ? output.size() : newline;
        std::string line = output.substr(line_start, line_end - line_start);
        line_start = newline == std::string::npos ? output.size() + 1 : newline + 1;

        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) {
            line.pop_back();
        }
        if (line.empty()) {
            continue;
        }

        std::string ssid;
        std::string bssid;
        std::string channel;
        std::string signal;
        std::string security;
        if (!split_nmcli_line(line, ssid, bssid, channel, signal, security)) {
            continue;
        }
        if (!seen.insert(bssid).second) {
            continue;
        }

        Target target;
        target.ssid = ssid;
        target.bssid = bssid;
        target.channel = parse_int(channel);
        target.signal = parse_int(signal);
        target.security = security;
        targets.push_back(std::move(target));
    }

    std::sort(targets.begin(), targets.end(), [](const Target& left, const Target& right) {
        if (left.signal != right.signal) {
            return left.signal > right.signal;
        }
        return left.ssid < right.ssid;
    });

    if (targets.size() > 20) {
        targets.resize(20);
    }
    return targets;
}

} // namespace wifizero
