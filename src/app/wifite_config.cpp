/*
 * SPDX-FileCopyrightText: 2026 sinXne0
 *
 * SPDX-License-Identifier: MIT
 */

#include "wifite_config.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <sstream>

namespace wifizero {
namespace {

const std::array<std::string, 5> kInterfaces{
    "auto", "wlan0", "wlan1", "wlan0mon", "mon0",
};

const std::array<std::string, 3> kBands{
    "ALL", "2.4G", "5G",
};

const std::array<std::string, 18> kChannels{
    "ALL", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13",
    "36", "40", "44", "48",
};

constexpr std::array<int, 7> kScanTimes{10, 20, 30, 45, 60, 90, 120};
constexpr std::array<int, 6> kPowers{0, -40, -50, -60, -70, -80};

constexpr std::array<const char*, 5> kAttacks{
    "AUTO", "WPA", "WPS", "PMKID", "WEP",
};

template <typename T, size_t N>
int find_index(const std::array<T, N>& values, const T& value) {
    const auto it = std::find(values.begin(), values.end(), value);
    return it == values.end() ? 0 : static_cast<int>(std::distance(values.begin(), it));
}

template <typename T, size_t N>
T stepped_value(const std::array<T, N>& values, const T& current, int delta) {
    int index = find_index(values, current);
    index = (index + delta + static_cast<int>(N)) % static_cast<int>(N);
    return values[static_cast<size_t>(index)];
}

} // namespace

std::filesystem::path capture_directory() {
    if (const char* data_home = std::getenv("XDG_DATA_HOME")) {
        if (data_home[0] == '/') {
            return std::filesystem::path(data_home) / "wifite-studio" / "captures";
        }
    }
    if (const char* home = std::getenv("HOME")) {
        if (home[0] == '/') {
            return std::filesystem::path(home) / ".local" / "share" / "wifite-studio" / "captures";
        }
    }
    return std::filesystem::path("/tmp/wifite-studio/captures");
}

std::string field_label(ConfigField field) {
    switch (field) {
        case ConfigField::Interface:     return "ADAPTER";
        case ConfigField::Band:          return "BAND";
        case ConfigField::Channel:       return "CHANNEL";
        case ConfigField::ScanSeconds:   return "SCAN TIME";
        case ConfigField::MinPower:      return "MIN POWER";
        case ConfigField::Attack:        return "ATTACK";
        case ConfigField::Passive:       return "PASSIVE";
        case ConfigField::KillConflicts: return "KILL CONFLICTS";
        case ConfigField::SkipCrack:     return "SKIP CRACK";
        case ConfigField::Daemon:        return "DAEMON";
        case ConfigField::Count:         return "";
    }
    return "";
}

std::string field_value(const WifiteConfig& config, ConfigField field) {
    switch (field) {
        case ConfigField::Interface:
            return config.interface_name.empty() ? "auto" : config.interface_name;
        case ConfigField::Band:
            switch (config.band) {
                case Band::All:           return "ALL";
                case Band::TwoPointFour:  return "2.4G";
                case Band::Five:          return "5G";
            }
            return "ALL";
        case ConfigField::Channel:
            return config.channel.empty() ? "ALL" : config.channel;
        case ConfigField::ScanSeconds:
            return std::to_string(config.scan_seconds) + "s";
        case ConfigField::MinPower:
            return config.min_power == 0 ? "OFF" : std::to_string(config.min_power);
        case ConfigField::Attack:
            switch (config.attack) {
                case AttackMode::Auto:  return "AUTO";
                case AttackMode::Wpa:   return "WPA";
                case AttackMode::Wps:   return "WPS";
                case AttackMode::Pmkid: return "PMKID";
                case AttackMode::Wep:   return "WEP";
            }
            return "AUTO";
        case ConfigField::Passive:
            return config.passive ? "ON" : "OFF";
        case ConfigField::KillConflicts:
            return config.kill_conflicts ? "ON" : "OFF";
        case ConfigField::SkipCrack:
            return config.skip_crack ? "ON" : "OFF";
        case ConfigField::Daemon:
            return config.daemon ? "ON" : "OFF";
        case ConfigField::Count:
            return "";
    }
    return "";
}

void cycle_field(WifiteConfig& config, ConfigField field, int delta) {
    if (delta == 0) {
        return;
    }

    switch (field) {
        case ConfigField::Interface: {
            std::string current = config.interface_name.empty() ? "auto" : config.interface_name;
            config.interface_name = stepped_value(kInterfaces, current, delta);
            break;
        }
        case ConfigField::Band: {
            const int current = static_cast<int>(config.band);
            const int count = static_cast<int>(kBands.size());
            config.band = static_cast<Band>((current + delta + count) % count);
            break;
        }
        case ConfigField::Channel:
            config.channel = stepped_value(kChannels, config.channel, delta);
            break;
        case ConfigField::ScanSeconds:
            config.scan_seconds = stepped_value(kScanTimes, config.scan_seconds, delta);
            break;
        case ConfigField::MinPower:
            config.min_power = stepped_value(kPowers, config.min_power, delta);
            break;
        case ConfigField::Attack: {
            const int current = static_cast<int>(config.attack);
            const int count = static_cast<int>(kAttacks.size());
            config.attack = static_cast<AttackMode>((current + delta + count) % count);
            break;
        }
        case ConfigField::Passive:
            config.passive = delta > 0 ? !config.passive : !config.passive;
            break;
        case ConfigField::KillConflicts:
            config.kill_conflicts = !config.kill_conflicts;
            break;
        case ConfigField::SkipCrack:
            config.skip_crack = !config.skip_crack;
            break;
        case ConfigField::Daemon:
            config.daemon = !config.daemon;
            break;
        case ConfigField::Count:
            break;
    }
}

std::string target_summary(const Target& target) {
    if (!target.valid()) {
        return "ALL TARGETS";
    }
    if (target.ssid.empty()) {
        return target.bssid;
    }
    return target.ssid + " (" + target.bssid + ")";
}

std::vector<std::string> build_wifite_argv(const WifiteConfig& config,
                                           const Target& target,
                                           const std::filesystem::path& capture_dir) {
    // The Store package cannot ship a sudoers rule, so ask sudo to read the
    // operator's password from the PTY instead of relying on NOPASSWD.
    std::vector<std::string> argv{
        "sudo", "-S", "-p", "", "/usr/sbin/wifite",
    };

    if (config.verbose) {
        argv.push_back("-v");
    }
    if (config.interface_name != "auto" && !config.interface_name.empty()) {
        argv.push_back("-i");
        argv.push_back(config.interface_name);
    }

    switch (config.band) {
        case Band::All:
            argv.push_back("-ab");
            break;
        case Band::TwoPointFour:
            argv.push_back("-2");
            break;
        case Band::Five:
            argv.push_back("-5");
            break;
    }

    if (config.channel != "ALL" && !config.channel.empty()) {
        argv.push_back("-c");
        argv.push_back(config.channel);
    }

    argv.push_back("-p");
    argv.push_back(std::to_string(config.scan_seconds));

    if (config.min_power != 0) {
        argv.push_back("-pow");
        argv.push_back(std::to_string(config.min_power));
    }

    if (target.valid()) {
        argv.push_back("-b");
        argv.push_back(target.bssid);
    }

    if (config.kill_conflicts) {
        argv.push_back("--kill");
    }
    if (config.passive) {
        argv.push_back("--nodeauths");
    } else {
        argv.push_back("--num-deauths");
        argv.push_back("5");
    }
    if (config.daemon) {
        argv.push_back("--daemon");
    }

    switch (config.attack) {
        case AttackMode::Auto:
            break;
        case AttackMode::Wpa:
            argv.push_back("--wpa");
            break;
        case AttackMode::Wps:
            argv.push_back("--wps");
            break;
        case AttackMode::Pmkid:
            argv.push_back("--pmkid");
            break;
        case AttackMode::Wep:
            argv.push_back("--wep");
            break;
    }

    argv.push_back("--hs-dir");
    argv.push_back(capture_dir.string());
    if (config.skip_crack) {
        argv.push_back("--skip-crack");
    }

    return argv;
}

std::vector<std::string> build_nmcli_argv(const std::string& interface_name) {
    std::vector<std::string> argv{
        "nmcli",
        "--terse",
        "--fields",
        "SSID,BSSID,CHAN,SIGNAL,SECURITY",
        "device",
        "wifi",
        "list",
    };
    if (!interface_name.empty() && interface_name != "auto") {
        argv.push_back("ifname");
        argv.push_back(interface_name);
    }
    argv.push_back("--rescan");
    argv.push_back("auto");
    return argv;
}

std::string join_argv(const std::vector<std::string>& argv) {
    std::ostringstream stream;
    for (size_t i = 0; i < argv.size(); ++i) {
        if (i != 0) {
            stream << ' ';
        }
        const std::string& arg = argv[i];
        if (arg.find(' ') != std::string::npos) {
            stream << '"' << arg << '"';
        } else {
            stream << arg;
        }
    }
    return stream.str();
}

} // namespace wifizero
