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
    TwoPointFour,
    Five,
    All,
};

enum class AttackMode {
    Auto,
    Wpa,
    Wpa3,
    Owe,
    Wps,
    Pmkid,
    Wep,
};

enum class WpsTool {
    Reaver,
    Bully,
};

struct WifiteConfig {
    std::string interface_name{"ask"};
    Band band{Band::TwoPointFour};
    std::string channel{"ALL"};
    int pillage_seconds{0};
    int min_power{0};
    bool verbose{false};
    bool infinite{false};
    bool random_mac{false};
    bool kill_conflicts{false};
    bool skip_crack{false};
    int first{0};
    bool ignore_cracked{false};
    bool clients_only{false};
    bool show_bssids{false};
    bool show_manufacturers{false};
    bool passive{false};
    int num_deauths{1};
    bool daemon{false};
    AttackMode attack{AttackMode::Auto};
    WpsTool wps_tool{WpsTool::Reaver};
    bool wps_only{false};
    bool no_wps{false};
    bool ignore_locks{false};
    int pmkid_timeout{300};
    int wps_time{300};
    bool new_handshake{false};
};

struct Target {
    std::string ssid;
    std::string bssid;
    int channel{0};
    int signal{0};
    std::string security;
    std::string wps{"n/a"};
    int clients{0};

    bool valid() const { return !bssid.empty(); }
    std::string label() const { return ssid.empty() ? std::string("<hidden>") : ssid; }
};

enum class ConfigField {
    Verbose = 0,
    Interface,
    Band,
    Channel,
    PillageSeconds,
    MinPower,
    Infinite,
    RandomMac,
    KillConflicts,
    SkipCrack,
    First,
    IgnoreCracked,
    ClientsOnly,
    ShowBssids,
    ShowManufacturers,
    Passive,
    NumDeauths,
    Daemon,
    Attack,
    WpsTool,
    WpsOnly,
    NoWps,
    IgnoreLocks,
    PmkidTimeout,
    WpsTime,
    NewHandshake,
    Count,
};

constexpr int kConfigFieldCount = static_cast<int>(ConfigField::Count);
constexpr int kConfigPageSize = 6;
constexpr int kConfigPageCount = (kConfigFieldCount + kConfigPageSize - 1) / kConfigPageSize;

std::filesystem::path capture_directory();

std::string config_page_title(int page);
std::string field_label(ConfigField field);
std::string field_value(const WifiteConfig& config, ConfigField field);
void cycle_field(WifiteConfig& config, ConfigField field, int delta);
std::string target_summary(const Target& target);
std::string encryption_label(const Target& target);

std::vector<std::string> build_wifite_argv(const WifiteConfig& config,
                                            const Target& target,
                                            const std::filesystem::path& capture_dir);
std::vector<std::string> build_nmcli_argv(const std::string& interface_name);
std::string join_argv(const std::vector<std::string>& argv);

} // namespace wifizero
