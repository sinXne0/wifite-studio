/*
 * SPDX-FileCopyrightText: 2026 sinXne0
 *
 * SPDX-License-Identifier: MIT
 */

#include "wifite_config.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <sstream>

namespace wifizero {
namespace {

const std::array<std::string, 5> kInterfaces{
    "ask", "wlan0", "wlan1", "wlan0mon", "mon0",
};

const std::array<std::string, 3> kBands{
    "2.4G", "5G", "ALL",
};

const std::array<std::string, 21> kChannels{
    "ALL", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10",
    "11", "12", "13", "14", "36", "40", "44", "48", "149", "165",
};

constexpr std::array<int, 8> kPillageTimes{0, 10, 20, 30, 45, 60, 90, 120};
constexpr std::array<int, 6> kPowers{0, -40, -50, -60, -70, -80};
constexpr std::array<int, 6> kFirstCounts{0, 1, 3, 5, 10, 20};
constexpr std::array<int, 5> kDeauthCounts{1, 3, 5, 10, 20};
constexpr std::array<int, 4> kPmkidTimes{60, 120, 300, 600};
constexpr std::array<int, 4> kWpsTimes{60, 120, 300, 600};

constexpr std::array<const char*, 7> kAttacks{
    "AUTO", "WPA", "WPA3", "OWE", "WPS", "PMKID", "WEP",
};

constexpr std::array<const char*, 2> kWpsTools{
    "REAVER", "BULLY",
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

std::string upper(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::toupper(c));
    });
    return value;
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

std::string config_page_title(int page) {
    switch (std::clamp(page, 0, kConfigPageCount - 1)) {
        case 0: return "SETTINGS";
        case 1: return "SETTINGS 2";
        case 2: return "SCAN";
        case 3: return "ATTACK";
        case 4: return "CAPTURE";
        default: return "SETTINGS";
    }
}

std::string field_label(ConfigField field) {
    switch (field) {
        case ConfigField::Verbose:          return "VERBOSE (-v)";
        case ConfigField::Interface:        return "ADAPTER (-i)";
        case ConfigField::Band:             return "BAND";
        case ConfigField::Channel:          return "CHANNEL (-c)";
        case ConfigField::PillageSeconds:   return "PILLAGE (-p)";
        case ConfigField::MinPower:         return "POWER (-pow)";
        case ConfigField::Infinite:         return "INFINITE";
        case ConfigField::RandomMac:        return "RANDOM MAC";
        case ConfigField::KillConflicts:    return "KILL CONFLICTS";
        case ConfigField::SkipCrack:        return "SKIP CRACK";
        case ConfigField::First:            return "FIRST";
        case ConfigField::IgnoreCracked:    return "IGNORE CRACKED (-ic)";
        case ConfigField::ClientsOnly:      return "CLIENTS ONLY";
        case ConfigField::ShowBssids:       return "SHOW BSSIDS";
        case ConfigField::ShowManufacturers: return "SHOW MFR";
        case ConfigField::Passive:          return "PASSIVE";
        case ConfigField::NumDeauths:       return "NUM DEAUTHS";
        case ConfigField::Daemon:           return "DAEMON";
        case ConfigField::Attack:           return "MODE";
        case ConfigField::WpsTool:          return "WPS TOOL";
        case ConfigField::WpsOnly:          return "WPS ONLY";
        case ConfigField::NoWps:            return "NO WPS";
        case ConfigField::IgnoreLocks:      return "IGNORE LOCKS";
        case ConfigField::PmkidTimeout:     return "PMKID TIME";
        case ConfigField::WpsTime:          return "WPS TIME";
        case ConfigField::NewHandshake:     return "NEW HS";
        case ConfigField::Count:            return "";
    }
    return "";
}

std::string field_value(const WifiteConfig& config, ConfigField field) {
    switch (field) {
        case ConfigField::Verbose:
            return config.verbose ? "ON" : "QUIET";
        case ConfigField::Interface:
            return config.interface_name.empty() ? "AUTO" : upper(config.interface_name);
        case ConfigField::Band:
            switch (config.band) {
                case Band::TwoPointFour: return "2.4G";
                case Band::Five:         return "5G";
                case Band::All:          return "ALL";
            }
            return "2.4G";
        case ConfigField::Channel:
            return config.channel.empty() ? "ALL" : upper(config.channel);
        case ConfigField::PillageSeconds:
            return config.pillage_seconds == 0
                       ? "OFF"
                       : std::to_string(config.pillage_seconds) + "s";
        case ConfigField::MinPower:
            return config.min_power == 0 ? "OFF" : std::to_string(config.min_power);
        case ConfigField::Infinite:
            return config.infinite ? "ON" : "OFF";
        case ConfigField::RandomMac:
            return config.random_mac ? "ON" : "OFF";
        case ConfigField::KillConflicts:
            return config.kill_conflicts ? "ON" : "OFF";
        case ConfigField::SkipCrack:
            return config.skip_crack ? "ON" : "OFF";
        case ConfigField::First:
            return config.first == 0 ? "OFF" : std::to_string(config.first);
        case ConfigField::IgnoreCracked:
            return config.ignore_cracked ? "ON" : "OFF";
        case ConfigField::ClientsOnly:
            return config.clients_only ? "ON" : "OFF";
        case ConfigField::ShowBssids:
            return config.show_bssids ? "ON" : "OFF";
        case ConfigField::ShowManufacturers:
            return config.show_manufacturers ? "ON" : "OFF";
        case ConfigField::Passive:
            return config.passive ? "PASSIVE" : "DEAUTH";
        case ConfigField::NumDeauths:
            return std::to_string(config.num_deauths);
        case ConfigField::Daemon:
            return config.daemon ? "ON" : "OFF";
        case ConfigField::Attack:
            switch (config.attack) {
                case AttackMode::Auto:  return "AUTO";
                case AttackMode::Wpa:   return "WPA";
                case AttackMode::Wpa3:  return "WPA3";
                case AttackMode::Owe:   return "OWE";
                case AttackMode::Wps:   return "WPS";
                case AttackMode::Pmkid: return "PMKID";
                case AttackMode::Wep:   return "WEP";
            }
            return "AUTO";
        case ConfigField::WpsTool:
            switch (config.wps_tool) {
                case WpsTool::Reaver: return "REAVER";
                case WpsTool::Bully:  return "BULLY";
            }
            return "REAVER";
        case ConfigField::WpsOnly:
            return config.wps_only ? "ON" : "OFF";
        case ConfigField::NoWps:
            return config.no_wps ? "ON" : "OFF";
        case ConfigField::IgnoreLocks:
            return config.ignore_locks ? "ON" : "OFF";
        case ConfigField::PmkidTimeout:
            return std::to_string(config.pmkid_timeout) + "s";
        case ConfigField::WpsTime:
            return std::to_string(config.wps_time) + "s";
        case ConfigField::NewHandshake:
            return config.new_handshake ? "ON" : "OFF";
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
            std::string current = config.interface_name.empty() ? "ask" : config.interface_name;
            config.interface_name = stepped_value(kInterfaces, current, delta);
            break;
        }
        case ConfigField::Band: {
            const int current = static_cast<int>(config.band);
            const int count = static_cast<int>(kBands.size());
            config.band = static_cast<Band>((current + delta + count) % count);
            break;
        }
        case ConfigField::Channel: {
            std::string current = config.channel.empty() ? "ALL" : upper(config.channel);
            config.channel = stepped_value(kChannels, current, delta);
            break;
        }
        case ConfigField::PillageSeconds:
            config.pillage_seconds = stepped_value(kPillageTimes, config.pillage_seconds, delta);
            break;
        case ConfigField::MinPower:
            config.min_power = stepped_value(kPowers, config.min_power, delta);
            break;
        case ConfigField::Infinite:
            config.infinite = !config.infinite;
            break;
        case ConfigField::RandomMac:
            config.random_mac = !config.random_mac;
            break;
        case ConfigField::KillConflicts:
            config.kill_conflicts = !config.kill_conflicts;
            break;
        case ConfigField::SkipCrack:
            config.skip_crack = !config.skip_crack;
            break;
        case ConfigField::First:
            config.first = stepped_value(kFirstCounts, config.first, delta);
            break;
        case ConfigField::IgnoreCracked:
            config.ignore_cracked = !config.ignore_cracked;
            break;
        case ConfigField::ClientsOnly:
            config.clients_only = !config.clients_only;
            break;
        case ConfigField::ShowBssids:
            config.show_bssids = !config.show_bssids;
            break;
        case ConfigField::ShowManufacturers:
            config.show_manufacturers = !config.show_manufacturers;
            break;
        case ConfigField::Passive:
            config.passive = !config.passive;
            break;
        case ConfigField::NumDeauths:
            config.num_deauths = stepped_value(kDeauthCounts, config.num_deauths, delta);
            break;
        case ConfigField::Daemon:
            config.daemon = !config.daemon;
            break;
        case ConfigField::Attack: {
            const int current = static_cast<int>(config.attack);
            const int count = static_cast<int>(kAttacks.size());
            config.attack = static_cast<AttackMode>((current + delta + count) % count);
            break;
        }
        case ConfigField::WpsTool: {
            const int current = static_cast<int>(config.wps_tool);
            const int count = static_cast<int>(kWpsTools.size());
            config.wps_tool = static_cast<WpsTool>((current + delta + count) % count);
            break;
        }
        case ConfigField::WpsOnly:
            config.wps_only = !config.wps_only;
            break;
        case ConfigField::NoWps:
            config.no_wps = !config.no_wps;
            break;
        case ConfigField::IgnoreLocks:
            config.ignore_locks = !config.ignore_locks;
            break;
        case ConfigField::PmkidTimeout:
            config.pmkid_timeout = stepped_value(kPmkidTimes, config.pmkid_timeout, delta);
            break;
        case ConfigField::WpsTime:
            config.wps_time = stepped_value(kWpsTimes, config.wps_time, delta);
            break;
        case ConfigField::NewHandshake:
            config.new_handshake = !config.new_handshake;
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

std::string encryption_label(const Target& target) {
    const std::string security = upper(target.security);
    if (security.empty() || security == "OPEN") {
        return "OPEN";
    }
    if (security.find("WPA3") != std::string::npos) {
        return "WPA3";
    }
    if (security.find("OWE") != std::string::npos) {
        return "OWE";
    }
    if (security.find("WPA2") != std::string::npos) {
        return "WPA2";
    }
    if (security.find("WPA") != std::string::npos) {
        return "WPA";
    }
    if (security.find("WEP") != std::string::npos) {
        return "WEP";
    }
    return "OPEN";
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
    if (config.interface_name != "ask" && !config.interface_name.empty()) {
        argv.push_back("-i");
        argv.push_back(config.interface_name);
    }

    switch (config.band) {
        case Band::TwoPointFour:
            argv.push_back("-2");
            break;
        case Band::Five:
            argv.push_back("-5");
            break;
        case Band::All:
            argv.push_back("-ab");
            break;
    }

    if (!config.channel.empty() && config.channel != "ALL") {
        argv.push_back("-c");
        argv.push_back(config.channel);
    }
    if (config.infinite) {
        argv.push_back("-inf");
    }
    if (config.random_mac) {
        argv.push_back("-mac");
    }
    if (config.pillage_seconds > 0) {
        argv.push_back("-p");
        argv.push_back(std::to_string(config.pillage_seconds));
    }
    if (config.min_power != 0) {
        argv.push_back("-pow");
        argv.push_back(std::to_string(config.min_power));
    }
    if (config.kill_conflicts) {
        argv.push_back("--kill");
    }
    if (config.skip_crack) {
        argv.push_back("--skip-crack");
    }
    if (config.first > 0) {
        argv.push_back("-first");
        argv.push_back(std::to_string(config.first));
    }

    if (target.valid()) {
        argv.push_back("-b");
        argv.push_back(target.bssid);
    } else if (!target.ssid.empty()) {
        argv.push_back("-e");
        argv.push_back(target.ssid);
    }

    if (config.ignore_cracked) {
        argv.push_back("-ic");
    }
    if (config.clients_only) {
        argv.push_back("--clients-only");
    }
    if (config.show_bssids) {
        argv.push_back("--showb");
    }
    if (config.show_manufacturers) {
        argv.push_back("--showm");
    }
    if (config.passive) {
        argv.push_back("--nodeauths");
    } else if (config.num_deauths != 1) {
        argv.push_back("--num-deauths");
        argv.push_back(std::to_string(config.num_deauths));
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
        case AttackMode::Wpa3:
            argv.push_back("--wpa3");
            break;
        case AttackMode::Owe:
            argv.push_back("--owe");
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

    if (config.wps_tool == WpsTool::Bully) {
        argv.push_back("--bully");
    }
    if (config.wps_only) {
        argv.push_back("--wps-only");
    }
    if (config.no_wps) {
        argv.push_back("--no-wps");
    }
    if (config.ignore_locks) {
        argv.push_back("--ignore-locks");
    }
    if (config.pmkid_timeout != 300) {
        argv.push_back("--pmkid-timeout");
        argv.push_back(std::to_string(config.pmkid_timeout));
    }
    if (config.wps_time != 300) {
        argv.push_back("--wps-time");
        argv.push_back(std::to_string(config.wps_time));
    }
    if (config.new_handshake) {
        argv.push_back("--new-hs");
    }

    argv.push_back("--hs-dir");
    argv.push_back(capture_dir.string());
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
    if (!interface_name.empty() && interface_name != "ask") {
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
