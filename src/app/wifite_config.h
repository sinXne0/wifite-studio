/*
 * SPDX-FileCopyrightText: 2026 sinXne0
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace wifizero {

enum class Band {
    All,
    TwoPointFour,
    Five,
};

enum class AttackMode {
    Auto,
    Wpa,
    Wps,
    Pmkid,
    Wep,
};

struct WifiteConfig {
    std::string interface_name{"auto"};
    Band band{Band::All};
    std::string channel{"ALL"};
    int scan_seconds{30};
    int min_power{0};
    AttackMode attack{AttackMode::Auto};
    bool passive{true};
    bool kill_conflicts{true};
    bool skip_crack{true};
    bool daemon{false};
    bool verbose{true};
};

struct Target {
    std::string ssid;
    std::string bssid;
    int channel{0};
    int signal{0};
    std::string security;

    bool valid() const { return !bssid.empty(); }
    std::string label() const { return ssid.empty() ? std::string("<hidden>") : ssid; }
};

enum class ConfigField {
    Interface = 0,
    Band,
    Channel,
    ScanSeconds,
    MinPower,
    Attack,
    Passive,
    KillConflicts,
    SkipCrack,
    Daemon,
    Count,
};

constexpr int kConfigFieldCount = static_cast<int>(ConfigField::Count);

std::filesystem::path capture_directory();

std::string field_label(ConfigField field);
std::string field_value(const WifiteConfig& config, ConfigField field);
void cycle_field(WifiteConfig& config, ConfigField field, int delta);
std::string target_summary(const Target& target);

std::vector<std::string> build_wifite_argv(const WifiteConfig& config,
                                            const Target& target,
                                            const std::filesystem::path& capture_dir);
std::vector<std::string> build_nmcli_argv(const std::string& interface_name);
std::string join_argv(const std::vector<std::string>& argv);

} // namespace wifizero
