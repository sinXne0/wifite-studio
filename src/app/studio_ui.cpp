/*
 * SPDX-FileCopyrightText: 2026 sinXne0
 *
 * SPDX-License-Identifier: MIT
 */

#include "studio_ui.h"

#include <sys/wait.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <utility>

#include "asset_manager.h"
#include "base_viewmodel.h"
#include "linux_input.h"
#include "logger.h"
#include "screenshot_service.h"
#include "target_scan.h"
#include "theme.h"
#include "toast.h"
#include "wifite_config.h"

namespace wifizero {
namespace {

constexpr int kHeaderHeight = 24;
constexpr int kActionBarHeight = 30;
constexpr int kContentTop = 27;
constexpr bool kAlwaysDark = true;

const std::array<const char*, 10> kHelpLines{
    "SETTINGS  -i -c -ab/-2/-5 -p -pow -inf",
    "ATTACK    --wpa --wpa3 --owe --wps --pmkid",
    "SCAN      NUM ESSID CH ENCR PWR WPS CLIENT",
    "SELECT    Select target(s) (1-N) by number",
    "OK activates   5 ALL   6 SEL   7 RUN",
    "Z / C / F / X or arrow keys move selection",
    "4 - 8  press the shown action",
    "ESC back / long hold exit  Fn+H help",
    "Use only on networks you are authorized to assess.",
    "sudo password is typed on the LCD for runs.",
};

// Wifite Studio is intentionally always dark: no light palette is reachable.
lv_color_t accent_color() {
    return lv_color_hex(0x63e2b7);
}

lv_color_t text_color() {
    return lv_color_hex(0xe6e6e6);
}

lv_color_t muted_color() {
    return lv_color_hex(0x9c9ca6);
}

lv_color_t card_color() {
    return lv_color_hex(0x18181c);
}

lv_color_t border_color() {
    return lv_color_hex(0x3d3d3d);
}

const lv_font_t* ui_font(app::AssetManager& assets,
                         uint32_t size,
                         app::StandardFontWeight weight = app::StandardFontWeight::Regular) {
    if (auto* font = assets.load_standard_font(size, weight)) {
        return font;
    }
    if (size <= 10) {
        return &lv_font_montserrat_10;
    }
    if (size <= 12) {
        return &lv_font_montserrat_12;
    }
    if (size <= 14) {
        return &lv_font_montserrat_14;
    }
    if (size <= 16) {
        return &lv_font_montserrat_16;
    }
    return &lv_font_montserrat_20;
}

std::string tidy(std::string value) {
    while (!value.empty() && (value.back() == '\r' || value.back() == '\n')) {
        value.pop_back();
    }
    return value;
}

std::string shorten(std::string value, size_t limit) {
    if (value.size() <= limit) {
        return value;
    }
    return value.substr(0, limit - 1) + "~";
}

bool is_capture_file(const std::filesystem::path& path) {
    std::string extension = path.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return extension == ".cap" || extension == ".pcap" || extension == ".pcapng" ||
           extension == ".hccapx" || extension == ".pmkid" || extension == ".csv" ||
           extension == ".xml";
}

} // namespace

std::string format_duration(std::chrono::milliseconds elapsed) {
    const auto total_seconds = static_cast<int>(elapsed.count() / 1000);
    const int minutes = total_seconds / 60;
    const int seconds = total_seconds % 60;
    char buffer[16];
    std::snprintf(buffer, sizeof(buffer), "%02d:%02d", minutes, seconds);
    return buffer;
}

StudioApp::StudioApp(viewmodel::BaseViewModel& view_model,
                     app::AssetManager& assets,
                     lv_display_t* display)
    : view_model_(view_model), assets_(assets), display_(display) {
    (void)display_;
    icon_paths_.resize(32);
}

StudioApp::~StudioApp() {
    platform::clear_global_key_listener(global_key_cb, this);

    if (poll_timer_) {
        lv_timer_delete(poll_timer_);
        poll_timer_ = nullptr;
    }

    if (help_panel_ && lv_obj_is_valid(help_panel_)) {
        lv_obj_delete(help_panel_);
        help_panel_ = nullptr;
    }
    if (password_panel_ && lv_obj_is_valid(password_panel_)) {
        lv_obj_delete(password_panel_);
        password_panel_ = nullptr;
    }

    for (auto* screen : screens_) {
        if (screen && lv_obj_is_valid(screen)) {
            lv_obj_delete(screen);
        }
    }

    toast_.reset();
}

void StudioApp::start() {
    toast_ = std::make_unique<view::widgets::Toast>(lv_layer_top(), view_model_, assets_);
    toast_->build();

    std::error_code filesystem_error;
    const auto captures = capture_directory();
    std::filesystem::create_directories(captures, filesystem_error);
    if (filesystem_error) {
        LOG_WARN("could not create capture directory {}: {}",
                 captures.string(),
                 filesystem_error.message());
    } else {
        LOG_INFO("capture directory: {}", captures.string());
    }

    // Optional screenshot fixtures: never used in normal device operation.
    if (std::getenv("WIFIZERO_DEMO_TARGETS")) {
        targets_.push_back(Target{"HOME-2G", "AA:BB:CC:11:22:33", 6, 72, "WPA2"});
        targets_.push_back(Target{"OFFICE-5G", "AA:BB:CC:44:55:66", 149, 64, "WPA2/WPA3"});
        targets_.push_back(Target{"GUEST-WIFI", "AA:BB:CC:77:88:99", 11, 51, "WPA2"});
        targets_.push_back(Target{"CAFE-NET", "AA:BB:CC:9A:9B:9C", 36, 43, "OPEN"});
        selected_target_ = 2;
        scan_target_count_ = targets_.size() - 1;
        scan_client_count_ = 0;
        target_prompt_active_ = true;
    }
    if (std::getenv("WIFIZERO_DEMO_LIVE")) {
        demo_output_ =
            "[*] Scanning... Found 4 target(s), 0 client(s). Ctrl+C when ready\n"
            "[+] (1/1) OFFICE-5G  WPA handshake\n"
            "[+] Using handshake from hs/handshake.cap\n"
            "[+] Skipping crack (--skip-crack)\n"
            "[+] Finished attacking 1 target(s), exiting";
    }

    build_dashboard();
    build_config();
    build_targets();
    build_live();
    build_results();
    build_help();
    build_password_prompt();

    poll_timer_ = lv_timer_create(poll_timer_cb, 180, this);
    platform::set_global_key_listener(global_key_cb, this);

    show_screen(Screen::Dashboard);
    toast_->show("AUTHORIZED NETWORKS ONLY", view::widgets::ToastTone::Warning, 4200);
}

lv_obj_t* StudioApp::create_screen(Screen screen, const char* title, const char* icon) {
    const auto index = static_cast<size_t>(screen);
    if (screens_[index]) {
        return screens_[index];
    }

    auto* root = lv_obj_create(nullptr);
    lv_obj_remove_style_all(root);
    lv_obj_clear_flag(root, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(root, view::kScreenWidth, view::kScreenHeight);
    lv_obj_set_style_bg_color(root, view::palette(kAlwaysDark).background, 0);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);

    add_header(root, screen);
    if (title) {
        lv_label_set_text(header_titles_[index], title);
    }
    if (icon && header_icons_[index]) {
        const auto path_index = icon_path_index_++;
        if (path_index < icon_paths_.size()) {
            icon_paths_[path_index] = "A:" + assets_.resolve(std::string("images/") + icon).string();
            lv_image_set_src(header_icons_[index], icon_paths_[path_index].c_str());
        }
    }
    screens_[index] = root;
    return root;
}

void StudioApp::add_header(lv_obj_t* root, Screen screen) {
    const auto index = static_cast<size_t>(screen);

    auto* header = lv_obj_create(root);
    lv_obj_remove_style_all(header);
    lv_obj_set_size(header, view::kScreenWidth, kHeaderHeight);
    lv_obj_align(header, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_clear_flag(header, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(header, lv_color_hex(0x0d1215), 0);
    lv_obj_set_style_bg_opa(header, LV_OPA_COVER, 0);

    header_icons_[index] = lv_image_create(header);
    lv_obj_set_size(header_icons_[index], 16, 16);
    lv_obj_set_pos(header_icons_[index], 5, 4);
    lv_image_set_scale(header_icons_[index], 128);
    lv_image_set_align(header_icons_[index], LV_IMAGE_ALIGN_CENTER);

    header_titles_[index] = lv_label_create(header);
    lv_obj_set_size(header_titles_[index], 180, 16);
    lv_obj_set_pos(header_titles_[index], 25, 4);
    lv_obj_set_style_text_font(header_titles_[index], ui_font(assets_, 12), 0);
    lv_obj_set_style_text_color(header_titles_[index], lv_color_hex(0xf2fff9), 0);
    lv_label_set_long_mode(header_titles_[index], LV_LABEL_LONG_DOT);

    header_statuses_[index] = lv_label_create(header);
    lv_obj_set_size(header_statuses_[index], 104, 16);
    lv_obj_set_pos(header_statuses_[index], 210, 4);
    lv_obj_set_style_text_font(header_statuses_[index],
                               ui_font(assets_, 10),
                               0);
    lv_obj_set_style_text_color(header_statuses_[index], accent_color(), 0);
    lv_obj_set_style_text_align(header_statuses_[index], LV_TEXT_ALIGN_RIGHT, 0);
    lv_label_set_text(header_statuses_[index], "READY");
}

void StudioApp::add_action_bar(lv_obj_t* root,
                               Screen screen,
                               const std::array<const char*, kActionCount>& labels) {
    const auto screen_index = static_cast<size_t>(screen);
    const auto font = ui_font(assets_, 10);

    for (int index = 0; index < kActionCount; ++index) {
        auto* button = lv_obj_create(root);
        lv_obj_remove_style_all(button);
        lv_obj_set_size(button, 60, kActionBarHeight - 4);
        lv_obj_set_pos(button, 4 + index * 62, kHeaderHeight + 116);
        lv_obj_clear_flag(button, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(button, 4, 0);
        lv_obj_set_style_bg_color(button, card_color(), 0);
        lv_obj_set_style_bg_opa(button, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(button, 1, 0);
        lv_obj_set_style_border_color(button, border_color(), 0);
        lv_obj_set_style_pad_all(button, 0, 0);
        lv_obj_set_style_bg_color(button, accent_color(), LV_STATE_PRESSED);

        auto* label = lv_label_create(button);
        lv_label_set_text(label, labels[static_cast<size_t>(index)]);
        lv_obj_center(label);
        lv_obj_set_style_text_font(label, font, 0);
        lv_obj_set_style_text_color(label, text_color(), 0);

        auto* action = new Action{this, screen, index};
        lv_obj_add_event_cb(button, action_clicked_cb, LV_EVENT_CLICKED, action);
        lv_obj_add_event_cb(button, action_deleted_cb, LV_EVENT_DELETE, action);
        action_buttons_[screen_index][static_cast<size_t>(index)] = button;
    }
}

lv_obj_t* StudioApp::add_box(lv_obj_t* parent, int x, int y, int width, int height) {
    auto* box = lv_obj_create(parent);
    lv_obj_remove_style_all(box);
    lv_obj_set_size(box, width, height);
    lv_obj_set_pos(box, x, y);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(box, 5, 0);
    lv_obj_set_style_bg_color(box, card_color(), 0);
    lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(box, 1, 0);
    lv_obj_set_style_border_color(box, border_color(), 0);
    lv_obj_set_style_pad_all(box, 0, 0);
    return box;
}

lv_obj_t* StudioApp::add_label(lv_obj_t* parent,
                               const char* text,
                               int x,
                               int y,
                               int width,
                               int height,
                               bool right,
                               bool small) {
    auto* label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_size(label, width, height);
    lv_obj_set_pos(label, x, y);
    lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
    const auto font = ui_font(assets_, small ? 10 : 11);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, text_color(), 0);
    lv_obj_set_style_text_align(label, right ? LV_TEXT_ALIGN_RIGHT : LV_TEXT_ALIGN_LEFT, 0);
    return label;
}

lv_obj_t* StudioApp::add_image(lv_obj_t* parent, const char* name, int x, int y, int size) {
    auto* image = lv_image_create(parent);
    lv_obj_set_size(image, size, size);
    lv_obj_set_pos(image, x, y);
    lv_image_set_scale(image, static_cast<uint32_t>(size * 256 / 32));
    lv_image_set_align(image, LV_IMAGE_ALIGN_CENTER);

    const auto path_index = icon_path_index_++;
    if (path_index < icon_paths_.size()) {
        icon_paths_[path_index] = "A:" + assets_.resolve(std::string("images/") + name).string();
        lv_image_set_src(image, icon_paths_[path_index].c_str());
    }
    return image;
}

lv_obj_t* StudioApp::add_table_label(lv_obj_t* parent,
                                     const char* text,
                                     int x,
                                     int y,
                                     int width,
                                     bool right) {
    auto* label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_size(label, width, 12);
    lv_obj_set_pos(label, x, y);
    lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(label, ui_font(assets_, 9), 0);
    lv_obj_set_style_text_color(label, text_color(), 0);
    lv_obj_set_style_text_align(label, right ? LV_TEXT_ALIGN_RIGHT : LV_TEXT_ALIGN_LEFT, 0);
    return label;
}

void StudioApp::build_dashboard() {
    auto* root = create_screen(Screen::Dashboard, "WIFITE2", "shield.png");
    auto* card = add_box(root, 5, kContentTop, 310, 76);
    for (int index = 0; index < 4; ++index) {
        dashboard_lines_[static_cast<size_t>(index)] =
            add_label(card, "", 8, 5 + index * 18, 292, 16, false, false);
    }

    auto* banner = add_box(root, 5, 107, 310, 29);
    dashboard_banner_ = banner;
    add_image(banner, "check.png", 6, 5, 18);
    dashboard_target_ = add_label(banner, "AUTHORIZED NETWORKS ONLY", 30, 6, 272, 16);

    add_action_bar(root,
                   Screen::Dashboard,
                   {"4 SCAN", "5 TGT", "6 RUN", "7 CFG", "8 HELP"});
    refresh_dashboard();
}

void StudioApp::build_config() {
    auto* root = create_screen(Screen::Config, "SETTINGS", "gear.png");
    for (int index = 0; index < kVisibleConfigRows; ++index) {
        auto* row = add_box(root, 5, kContentTop + index * 18, 310, 16);
        config_rows_[static_cast<size_t>(index)] = row;
        config_labels_[static_cast<size_t>(index)][0] = add_label(row, "", 8, 0, 130, 16);
        config_labels_[static_cast<size_t>(index)][1] = add_label(row, "", 140, 0, 160, 16, true);
    }

    add_action_bar(root,
                   Screen::Config,
                   {"4 -", "5 +", "6 PAGE", "7 BACK", "8 RESET"});
    refresh_config();
}

void StudioApp::build_targets() {
    auto* root = create_screen(Screen::Targets, "SCAN RESULTS", "radar.png");
    target_status_ = add_label(root, "READY TO SCAN", 8, 27, 304, 22, false, true);
    lv_label_set_long_mode(target_status_, LV_LABEL_LONG_WRAP);

    constexpr std::array<int, kTargetColumns> kColumnX{4, 26, 124, 150, 188, 218, 256};
    constexpr std::array<int, kTargetColumns> kColumnW{22, 96, 24, 36, 28, 36, 46};
    constexpr std::array<const char*, kTargetColumns> kColumnNames{
        "NUM", "ESSID", "CH", "ENCR", "PWR", "WPS", "CLIENT",
    };

    for (int column = 0; column < kTargetColumns; ++column) {
        auto* cell = add_table_label(root,
                                     kColumnNames[static_cast<size_t>(column)],
                                     5 + kColumnX[static_cast<size_t>(column)],
                                     52,
                                     kColumnW[static_cast<size_t>(column)],
                                     column >= 2);
        lv_obj_set_style_text_color(cell, accent_color(), 0);
        target_header_cells_[static_cast<size_t>(column)] = cell;
    }

    for (int index = 0; index < kVisibleTargetRows; ++index) {
        auto* row = add_box(root, 5, 65 + index * 12, 310, 11);
        target_rows_[static_cast<size_t>(index)] = row;
        for (int column = 0; column < kTargetColumns; ++column) {
            target_cells_[static_cast<size_t>(index)][static_cast<size_t>(column)] =
                add_table_label(row,
                                "",
                                kColumnX[static_cast<size_t>(column)],
                                0,
                                kColumnW[static_cast<size_t>(column)],
                                column >= 2);
        }
    }

    add_action_bar(root,
                   Screen::Targets,
                   {"4 SCAN", "5 ALL", "6 SEL", "7 RUN", "8 BACK"});
    refresh_targets();
}

void StudioApp::build_live() {
    auto* root = create_screen(Screen::Live, "ATTACK LOG", "play.png");
    live_elapsed_ = add_label(root, "IDLE 00:00", 8, 28, 150, 14, false, true);
    live_target_ = add_label(root, "ALL TARGETS", 160, 28, 150, 14, true, true);

    auto* output_box = add_box(root, 5, 44, 310, 92);
    live_output_ = lv_label_create(output_box);
    lv_obj_set_size(live_output_, 298, 84);
    lv_obj_set_pos(live_output_, 6, 4);
    lv_label_set_text(live_output_, "[!] No output captured.");
    lv_label_set_long_mode(live_output_, LV_LABEL_LONG_WRAP);
    const auto font = ui_font(assets_, 10);
    lv_obj_set_style_text_font(live_output_, font, 0);
    lv_obj_set_style_text_color(live_output_, text_color(), 0);

    add_action_bar(root,
                   Screen::Live,
                   {"4 STOP", "5 CLEAR", "6 RESULT", "7 DASH", "8 HELP"});
    refresh_live();
}

void StudioApp::build_results() {
    auto* root = create_screen(Screen::Results, "RESULTS", "check.png");
    auto* card = add_box(root, 5, kContentTop, 310, 108);
    for (int index = 0; index < 5; ++index) {
        result_lines_[static_cast<size_t>(index)] =
            add_label(card, "", 8, 6 + index * 20, 292, 18, false, index > 2);
    }

    add_action_bar(root,
                   Screen::Results,
                   {"4 RERUN", "5 FILES", "6 DETAIL", "7 DASH", "8 EXIT"});
    refresh_results();
}

void StudioApp::build_help() {
    help_panel_ = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(help_panel_);
    lv_obj_set_size(help_panel_, 306, 156);
    lv_obj_center(help_panel_);
    lv_obj_clear_flag(help_panel_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(help_panel_, 8, 0);
    lv_obj_set_style_bg_color(help_panel_, card_color(), 0);
    lv_obj_set_style_bg_opa(help_panel_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(help_panel_, 2, 0);
    lv_obj_set_style_border_color(help_panel_, accent_color(), 0);
    lv_obj_set_style_pad_all(help_panel_, 0, 0);

    auto* title = lv_label_create(help_panel_);
    lv_label_set_text(title, "WIFITE STUDIO - CONTROLS");
    lv_obj_set_size(title, 286, 18);
    lv_obj_set_pos(title, 10, 7);
    lv_obj_set_style_text_font(title, ui_font(assets_, 12), 0);
    lv_obj_set_style_text_color(title, accent_color(), 0);

    auto* body = lv_label_create(help_panel_);
    std::string text;
    for (size_t index = 0; index < kHelpLines.size(); ++index) {
        if (index != 0) {
            text += '\n';
        }
        text += kHelpLines[index];
    }
    lv_label_set_text(body, text.c_str());
    lv_label_set_long_mode(body, LV_LABEL_LONG_WRAP);
    lv_obj_set_size(body, 286, 120);
    lv_obj_set_pos(body, 10, 28);
    const auto font = ui_font(assets_, 10);
    lv_obj_set_style_text_font(body, font, 0);
    lv_obj_set_style_text_color(body, text_color(), 0);

    lv_obj_add_flag(help_panel_, LV_OBJ_FLAG_HIDDEN);
}

void StudioApp::build_password_prompt() {
    password_panel_ = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(password_panel_);
    lv_obj_set_size(password_panel_, 306, 92);
    lv_obj_center(password_panel_);
    lv_obj_clear_flag(password_panel_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(password_panel_, 8, 0);
    lv_obj_set_style_bg_color(password_panel_, card_color(), 0);
    lv_obj_set_style_bg_opa(password_panel_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(password_panel_, 2, 0);
    lv_obj_set_style_border_color(password_panel_, accent_color(), 0);
    lv_obj_set_style_pad_all(password_panel_, 0, 0);

    auto* title = lv_label_create(password_panel_);
    lv_label_set_text(title, "SUDO PASSWORD");
    lv_obj_set_pos(title, 10, 7);
    lv_obj_set_style_text_font(title, ui_font(assets_, 12), 0);
    lv_obj_set_style_text_color(title, accent_color(), 0);

    auto* hint = lv_label_create(password_panel_);
    lv_label_set_text(hint, "Type password  OK run  ESC cancel");
    lv_obj_set_pos(hint, 10, 27);
    lv_obj_set_style_text_font(hint, ui_font(assets_, 9), 0);
    lv_obj_set_style_text_color(hint, muted_color(), 0);

    password_value_ = lv_label_create(password_panel_);
    lv_obj_set_size(password_value_, 286, 24);
    lv_obj_set_pos(password_value_, 10, 50);
    lv_obj_set_style_text_font(password_value_, ui_font(assets_, 12), 0);
    lv_obj_set_style_text_color(password_value_, text_color(), 0);

    lv_obj_add_flag(password_panel_, LV_OBJ_FLAG_HIDDEN);
}

void StudioApp::refresh_password_prompt() {
    if (!password_value_) {
        return;
    }
    std::string masked(password_buffer_.size(), '*');
    if (masked.empty()) {
        masked = "(empty)";
    }
    lv_label_set_text(password_value_, masked.c_str());
}

void StudioApp::show_password_prompt() {
    password_buffer_.clear();
    awaiting_password_ = true;
    refresh_password_prompt();
    if (password_panel_) {
        lv_obj_remove_flag(password_panel_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(password_panel_);
    }
}

void StudioApp::hide_password_prompt() {
    awaiting_password_ = false;
    password_buffer_.clear();
    if (password_panel_) {
        lv_obj_add_flag(password_panel_, LV_OBJ_FLAG_HIDDEN);
    }
}

void StudioApp::show_screen(Screen screen) {
    if (screen < Screen::Dashboard || screen >= Screen::Count) {
        return;
    }
    current_screen_ = screen;
    refresh_current();
    if (screens_[static_cast<size_t>(screen)]) {
        lv_screen_load(screens_[static_cast<size_t>(screen)]);
    }
}

void StudioApp::refresh_header() {
    const auto index = static_cast<size_t>(current_screen_);
    if (!header_statuses_[index]) {
        return;
    }

    std::string status;
    switch (current_screen_) {
        case Screen::Dashboard:
            status = run_process_.running() ? "RUNNING" : "READY";
            break;
        case Screen::Config: {
            const int page = selected_field_ / kConfigPageSize + 1;
            char buffer[16];
            std::snprintf(buffer, sizeof(buffer), "CFG %d/%d", page, kConfigPageCount);
            status = buffer;
            break;
        }
        case Screen::Targets:
            status = scan_process_.running()
                         ? "SCANNING"
                         : std::to_string(targets_.empty() ? 0 : targets_.size() - 1) + " AP";
            break;
        case Screen::Live:
            status = run_process_.running() ? "LIVE" : "DONE";
            break;
        case Screen::Results:
            status = "SUMMARY";
            break;
        case Screen::Count:
            break;
    }
    lv_label_set_text(header_statuses_[index], status.c_str());
}

void StudioApp::refresh_dashboard() {
    char line[128];

    std::snprintf(line,
                  sizeof(line),
                  "wifite2 2.8.1   -i %s   %s",
                  field_value(config_, ConfigField::Interface).c_str(),
                  field_value(config_, ConfigField::Band).c_str());
    lv_label_set_text(dashboard_lines_[0], line);

    std::snprintf(line,
                  sizeof(line),
                  "-c %s   -p %s   -pow %s",
                  field_value(config_, ConfigField::Channel).c_str(),
                  field_value(config_, ConfigField::PillageSeconds).c_str(),
                  field_value(config_, ConfigField::MinPower).c_str());
    lv_label_set_text(dashboard_lines_[1], line);

    std::snprintf(line,
                  sizeof(line),
                  "MODE %s   %s   -v %s",
                  field_value(config_, ConfigField::Attack).c_str(),
                  field_value(config_, ConfigField::Passive).c_str(),
                  field_value(config_, ConfigField::Verbose).c_str());
    lv_label_set_text(dashboard_lines_[2], line);

    const auto target = targets_.empty() ? Target{} : targets_[static_cast<size_t>(selected_target_)];
    std::snprintf(line, sizeof(line), "TARGET %s", target_summary(target).c_str());
    lv_label_set_text(dashboard_lines_[3], line);

    if (run_process_.running()) {
        lv_label_set_text(dashboard_target_, "RUNNING - PRESS 4 ON LIVE TO STOP");
    } else if (scan_process_.running()) {
        lv_label_set_text(dashboard_target_, "SCANNING NEARBY NETWORKS");
    } else {
        lv_label_set_text(dashboard_target_, "AUTHORIZED NETWORKS ONLY");
    }
}

void StudioApp::refresh_config() {
    const int start = (std::clamp(selected_field_, 0, kConfigFieldCount - 1) / kConfigPageSize) *
                      kConfigPageSize;

    for (int row = 0; row < kVisibleConfigRows; ++row) {
        auto* row_object = config_rows_[static_cast<size_t>(row)];
        const int field_index = start + row;
        if (field_index >= kConfigFieldCount) {
            lv_obj_add_flag(row_object, LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        lv_obj_remove_flag(row_object, LV_OBJ_FLAG_HIDDEN);

        const auto field = static_cast<ConfigField>(field_index);
        const bool selected = field_index == selected_field_;
        lv_obj_set_style_bg_color(row_object,
                                  selected ? accent_color() : card_color(),
                                  0);
        const auto selected_text = lv_color_hex(0x0b1113);
        lv_obj_set_style_text_color(config_labels_[static_cast<size_t>(row)][0],
                                    selected ? selected_text : text_color(),
                                    0);
        lv_obj_set_style_text_color(config_labels_[static_cast<size_t>(row)][1],
                                    selected ? selected_text : accent_color(),
                                    0);
        lv_label_set_text(config_labels_[static_cast<size_t>(row)][0], field_label(field).c_str());
        lv_label_set_text(config_labels_[static_cast<size_t>(row)][1], field_value(config_, field).c_str());
    }
}

void StudioApp::refresh_targets() {
    char status[160];
    if (target_prompt_active_) {
        const int count = targets_.empty() ? 0 : static_cast<int>(targets_.size()) - 1;
        std::snprintf(status,
                      sizeof(status),
                      "Select target(s) (1-%d) separated by commas, dashes or all:",
                      std::max(0, count));
    } else if (scan_process_.running()) {
        std::snprintf(status,
                      sizeof(status),
                      "Scanning... Found %zu target(s), %zu client(s). Ctrl+C when ready",
                      scan_target_count_,
                      scan_client_count_);
    } else if (!targets_.empty()) {
        std::snprintf(status,
                      sizeof(status),
                      "Found %zu target(s), %zu client(s). Ctrl+C when ready",
                      scan_target_count_,
                      scan_client_count_);
    } else {
        std::snprintf(status, sizeof(status), "READY TO SCAN - PRESS 4 TO SCAN");
    }
    if (target_status_) {
        lv_label_set_text(target_status_, status);
    }

    for (int row = 0; row < kVisibleTargetRows; ++row) {
        auto* row_object = target_rows_[static_cast<size_t>(row)];
        if (row >= static_cast<int>(targets_.size())) {
            lv_obj_add_flag(row_object, LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        lv_obj_remove_flag(row_object, LV_OBJ_FLAG_HIDDEN);

        const Target& target = targets_[static_cast<size_t>(row)];
        const bool selected = row == selected_target_;
        lv_obj_set_style_bg_color(row_object,
                                  selected ? accent_color() : card_color(),
                                  0);

        const auto selected_text = lv_color_hex(0x0b1113);
        char channel[16];
        char power[16];
        char clients[16];
        std::string num;
        std::string essid;
        std::string wps;

        if (row == 0) {
            num = "*";
            essid = "all";
            std::snprintf(channel, sizeof(channel), "-");
            std::snprintf(power, sizeof(power), "-");
            wps = "-";
            std::snprintf(clients, sizeof(clients), "-");
        } else {
            num = std::to_string(row) + (selected ? "*" : "");
            essid = shorten(target.label(), 16);
            std::snprintf(channel, sizeof(channel), "%d", target.channel);
            std::snprintf(power, sizeof(power), "%d%%", target.signal);
            wps = target.wps.empty() ? "n/a" : target.wps;
            std::snprintf(clients,
                          sizeof(clients),
                          target.clients > 0 ? "%d" : "-",
                          target.clients);
        }

        const std::array<std::string, kTargetColumns> values{
            num,
            essid,
            channel,
            row == 0 ? std::string("-") : encryption_label(target),
            power,
            wps,
            clients,
        };
        for (int column = 0; column < kTargetColumns; ++column) {
            auto* cell = target_cells_[static_cast<size_t>(row)][static_cast<size_t>(column)];
            lv_obj_set_style_text_color(cell,
                                        selected ? selected_text : text_color(),
                                        0);
            lv_label_set_text(cell, values[static_cast<size_t>(column)].c_str());
        }
    }
}

void StudioApp::refresh_live() {
    const auto elapsed = run_process_.elapsed();
    const auto duration = format_duration(elapsed);
    const bool use_demo_output = demo_output_.size() > 0 && run_process_.output().empty();
    char status[32];
    if (use_demo_output) {
        std::snprintf(status, sizeof(status), "DEMO %s", duration.c_str());
    } else if (run_process_.running()) {
        std::snprintf(status, sizeof(status), "RUNNING %s", duration.c_str());
    } else if (run_process_.exit_code() == 0) {
        std::snprintf(status, sizeof(status), "FINISHED %s", duration.c_str());
    } else if (run_process_.exit_code() > 0) {
        std::snprintf(status, sizeof(status), "EXIT %d %s", run_process_.exit_code(), duration.c_str());
    } else {
        std::snprintf(status, sizeof(status), "IDLE %s", duration.c_str());
    }
    lv_label_set_text(live_elapsed_, status);

    const auto target = targets_.empty() ? Target{} : targets_[static_cast<size_t>(selected_target_)];
    lv_label_set_text(live_target_, target_summary(target).c_str());

    const std::string& output = use_demo_output ? demo_output_ : run_process_.output();
    if (live_output_offset_ > output.size()) {
        live_output_offset_ = 0;
    }
    const auto lines = tail_lines(output.substr(live_output_offset_), kLiveLines);
    std::string text;
    if (lines.empty()) {
        text = run_process_.running() ? "[*] Waiting for wifite2 output..." : "[!] No output captured.";
    } else {
        for (const auto& line : lines) {
            if (!text.empty()) {
                text += '\n';
            }
            text += shorten(line, 44);
        }
    }
    lv_label_set_text(live_output_, text.c_str());
}

void StudioApp::refresh_results() {
    const auto duration = format_duration(run_process_.elapsed());
    const auto target = targets_.empty() ? Target{} : targets_[static_cast<size_t>(selected_target_)];
    const size_t attacked = target.valid() ? 1U : (targets_.empty() ? 0U : targets_.size() - 1U);
    char buffer[160];

    if (run_process_.exit_code() == 0) {
        std::snprintf(buffer,
                      sizeof(buffer),
                      "[+] Finished attacking %zu target(s), exiting",
                      attacked);
    } else if (run_process_.exit_code() == 130) {
        std::snprintf(buffer, sizeof(buffer), "[!] Interrupted, Shutting down...");
    } else if (run_process_.exit_code() > 0) {
        std::snprintf(buffer,
                      sizeof(buffer),
                      "[!] Command Failed (exit %d)",
                      run_process_.exit_code());
    } else {
        std::snprintf(buffer, sizeof(buffer), "[*] Attack in progress - %s", duration.c_str());
    }
    lv_label_set_text(result_lines_[0], buffer);

    std::snprintf(buffer, sizeof(buffer), "TARGET %s", target_summary(target).c_str());
    lv_label_set_text(result_lines_[1], shorten(buffer, 46).c_str());

    if (capture_files_.empty()) {
        lv_label_set_text(result_lines_[2], "[!] No handshakes found");
        std::snprintf(buffer, sizeof(buffer), "TIME %s", duration.c_str());
        lv_label_set_text(result_lines_[3], buffer);
        lv_label_set_text(result_lines_[4], "");
        return;
    }

    std::snprintf(buffer,
                  sizeof(buffer),
                  "[+] Saved %zu file(s) to",
                  capture_files_.size());
    lv_label_set_text(result_lines_[2], buffer);
    lv_label_set_text(result_lines_[3], shorten(capture_directory().string(), 46).c_str());
    lv_label_set_text(result_lines_[4], shorten(capture_files_.front(), 46).c_str());
}

void StudioApp::refresh_current() {
    refresh_header();
    switch (current_screen_) {
        case Screen::Dashboard:
            refresh_dashboard();
            break;
        case Screen::Config:
            refresh_config();
            break;
        case Screen::Targets:
            refresh_targets();
            break;
        case Screen::Live:
            refresh_live();
            break;
        case Screen::Results:
            refresh_results();
            break;
        case Screen::Count:
            break;
    }
}

void StudioApp::toast(const std::string& message, int tone, uint32_t duration_ms) {
    if (!toast_) {
        return;
    }
    const auto selected_tone = tone == 1   ? view::widgets::ToastTone::Success
                               : tone == 2 ? view::widgets::ToastTone::Warning
                               : tone == 3 ? view::widgets::ToastTone::Error
                                           : view::widgets::ToastTone::Default;
    toast_->show(message, selected_tone, duration_ms);
}

void StudioApp::move_selection(int delta) {
    if (current_screen_ == Screen::Config) {
        selected_field_ = std::clamp(selected_field_ + delta, 0, kConfigFieldCount - 1);
        refresh_config();
        return;
    }
    if (current_screen_ == Screen::Targets) {
        if (targets_.empty()) {
            return;
        }
        const int count = static_cast<int>(targets_.size());
        selected_target_ = (selected_target_ + delta + count) % count;
        refresh_targets();
    }
}

void StudioApp::activate_selection() {
    // OK always acts on the highlighted row or the screen's primary action.
    // Navigation keys never activate, including C.
    switch (current_screen_) {
        case Screen::Dashboard:
            on_action(Screen::Dashboard, 2); // RUN
            break;
        case Screen::Config:
            on_action(Screen::Config, 1); // +
            break;
        case Screen::Targets:
            on_action(Screen::Targets, 2); // SEL
            break;
        case Screen::Live:
            on_action(Screen::Live, 2); // RESULT
            break;
        case Screen::Results:
            on_action(Screen::Results, 0); // RERUN
            break;
        case Screen::Count:
            break;
    }
}

void StudioApp::toggle_help() {
    if (!help_panel_) {
        return;
    }
    if (lv_obj_has_flag(help_panel_, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_remove_flag(help_panel_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(help_panel_);
    } else {
        lv_obj_add_flag(help_panel_, LV_OBJ_FLAG_HIDDEN);
    }
}

void StudioApp::back() {
    if (help_panel_ && !lv_obj_has_flag(help_panel_, LV_OBJ_FLAG_HIDDEN)) {
        toggle_help();
        return;
    }
    if (current_screen_ == Screen::Live && run_process_.running()) {
        stop_run();
        toast("STOP REQUESTED - WIFITE IS FINISHING", 2);
        return;
    }
    if (current_screen_ == Screen::Dashboard) {
        toast("HOLD ESC TO EXIT", 2);
        return;
    }
    show_screen(Screen::Dashboard);
}

void StudioApp::start_scan() {
    if (scan_process_.running()) {
        toast("SCAN ALREADY RUNNING", 2);
        return;
    }

    targets_.clear();
    targets_.push_back(Target{});
    selected_target_ = 0;
    scan_target_count_ = 0;
    scan_client_count_ = 0;
    target_prompt_active_ = false;

    std::string error;
    if (!scan_process_.start(build_nmcli_argv(config_.interface_name), error)) {
        toast("SCAN FAILED: " + error, 3, 4200);
        return;
    }

    show_screen(Screen::Targets);
    toast("SCANNING NEARBY NETWORKS", 1);
}

void StudioApp::start_run() {
    if (run_process_.running()) {
        toast("WIFITE IS ALREADY RUNNING", 2);
        return;
    }

    if (!demo_output_.empty() && run_process_.output().empty()) {
        run_finished_handled_ = true;
        live_output_offset_ = 0;
        show_screen(Screen::Live);
        toast("SCREENSHOT DEMO OUTPUT", 1);
        return;
    }

    show_password_prompt();
}

void StudioApp::launch_run_with_password() {
    const std::string password = password_buffer_;
    hide_password_prompt();

    const auto captures = capture_directory();
    std::error_code filesystem_error;
    std::filesystem::create_directories(captures, filesystem_error);
    if (filesystem_error) {
        toast("CANNOT CREATE CAPTURE FOLDER", 3, 4200);
        return;
    }

    const auto target = targets_.empty() ? Target{} : targets_[static_cast<size_t>(selected_target_)];
    std::string error;
    if (!run_process_.start(build_wifite_argv(config_, target, captures), error)) {
        toast("START FAILED: " + error, 3, 4200);
        return;
    }
    if (!run_process_.write_input(password + "\n")) {
        run_process_.stop();
        toast("PASSWORD INPUT FAILED", 3, 4200);
        return;
    }

    run_finished_handled_ = false;
    live_output_offset_ = 0;
    capture_files_.clear();
    show_screen(Screen::Live);
    toast("WIFITE2 STARTED", 1);
}

void StudioApp::stop_run() {
    if (!run_process_.running()) {
        toast("NO RUN TO STOP", 2);
        return;
    }
    run_process_.stop();
    toast("STOP REQUESTED", 2);
}

void StudioApp::load_captures() {
    capture_files_.clear();
    std::error_code filesystem_error;
    const auto captures = capture_directory();
    if (!std::filesystem::is_directory(captures, filesystem_error)) {
        return;
    }

    std::vector<std::string> names;
    for (const auto& entry : std::filesystem::directory_iterator(captures, filesystem_error)) {
        if (entry.is_regular_file(filesystem_error) && is_capture_file(entry.path())) {
            names.push_back(entry.path().filename().string());
        }
    }
    std::sort(names.begin(), names.end());
    capture_files_ = std::move(names);
}

void StudioApp::finish_run() {
    if (run_finished_handled_) {
        return;
    }
    run_finished_handled_ = true;
    load_captures();
    refresh_results();
    show_screen(Screen::Results);

    if (run_process_.exit_code() == 0) {
        toast("FINISHED ATTACKING - EXITING", 1);
    } else if (run_process_.exit_code() == 130) {
        toast("ATTACK STOPPED", 2);
    } else {
        toast("ATTACK ENDED - CHECK DETAILS", 2, 4200);
    }
}

void StudioApp::on_action(Screen screen, int index) {
    if (index < 0 || index >= kActionCount) {
        return;
    }

    switch (screen) {
        case Screen::Dashboard:
            switch (index) {
                case 0: start_scan(); break;
                case 1: show_screen(Screen::Targets); break;
                case 2: start_run(); break;
                case 3: show_screen(Screen::Config); break;
                case 4: toggle_help(); break;
                default: break;
            }
            break;

        case Screen::Config:
            switch (index) {
                case 0:
                case 1:
                    cycle_field(config_,
                                 static_cast<ConfigField>(selected_field_),
                                 index == 0 ? -1 : 1);
                    refresh_config();
                    refresh_dashboard();
                    break;
                case 2:
                    selected_field_ = (selected_field_ + kConfigPageSize) % kConfigFieldCount;
                    refresh_config();
                    refresh_header();
                    break;
                case 3: show_screen(Screen::Dashboard); break;
                case 4:
                    config_ = WifiteConfig{};
                    selected_field_ = 0;
                    refresh_config();
                    refresh_dashboard();
                    toast("DEFAULTS RESTORED", 1);
                    break;
                default: break;
            }
            break;

        case Screen::Targets:
            switch (index) {
                case 0: start_scan(); break;
                case 1:
                    selected_target_ = 0;
                    target_prompt_active_ = false;
                    refresh_targets();
                    toast("ALL TARGETS SELECTED", 1);
                    break;
                case 2: {
                    const auto target = targets_.empty() ? Target{} : targets_[static_cast<size_t>(selected_target_)];
                    target_prompt_active_ = false;
                    refresh_targets();
                    toast("TARGET: " + target_summary(target), 1);
                    break;
                }
                case 3: start_run(); break;
                case 4: show_screen(Screen::Dashboard); break;
                default: break;
            }
            break;

        case Screen::Live:
            switch (index) {
                case 0: stop_run(); break;
                case 1:
                    live_output_offset_ = run_process_.output().size();
                    toast("OUTPUT VIEW CLEARED", 1);
                    break;
                case 2: show_screen(Screen::Results); break;
                case 3: show_screen(Screen::Dashboard); break;
                case 4: toggle_help(); break;
                default: break;
            }
            break;

        case Screen::Results:
            switch (index) {
                case 0: start_run(); break;
                case 1:
                    toast("CAPTURES: " + capture_directory().string(), 0, 5200);
                    break;
                case 2: show_screen(Screen::Live); break;
                case 3: show_screen(Screen::Dashboard); break;
                case 4: view_model_.request_quit(); break;
                default: break;
            }
            break;

        case Screen::Count:
            break;
    }
}

bool StudioApp::handle_key(uint32_t key, bool long_pressed) {
    if (awaiting_password_) {
        if (long_pressed) {
            return true;
        }
        if (key == LV_KEY_ESC) {
            hide_password_prompt();
            toast("RUN CANCELLED", 2);
            return true;
        }
        if (key == LV_KEY_ENTER) {
            launch_run_with_password();
            return true;
        }
        if (key == LV_KEY_BACKSPACE) {
            if (!password_buffer_.empty()) {
                password_buffer_.pop_back();
                refresh_password_prompt();
            }
            return true;
        }
        if (key >= 32 && key <= 126 && password_buffer_.size() < 64) {
            password_buffer_.push_back(static_cast<char>(key));
            refresh_password_prompt();
        }
        return true;
    }

    if (help_panel_ && !lv_obj_has_flag(help_panel_, LV_OBJ_FLAG_HIDDEN)) {
        if (!long_pressed) {
            toggle_help();
        }
        return true;
    }

    if (key == platform::kKeyPrintScreen) {
        if (!long_pressed) {
            const auto result = platform::screenshot::capture_active_screen();
            if (result.success) {
                LOG_INFO("screenshot saved: {}", result.path);
                toast_->show_highlighted("SAVED ",
                                         result.path,
                                         "",
                                         view::widgets::ToastTone::Success,
                                         5200,
                                         true);
            } else {
                toast("SCREENSHOT FAILED: " + result.error, 3, 4200);
            }
        }
        return true;
    }

    if (key == platform::kKeyHelp) {
        if (!long_pressed) {
            toggle_help();
        }
        return true;
    }

    if (long_pressed && key == LV_KEY_ESC) {
        view_model_.request_quit();
        return true;
    }

    if (key == LV_KEY_ESC) {
        if (!long_pressed) {
            back();
        }
        return true;
    }

    if (key == 'z' || key == 'Z' || key == LV_KEY_LEFT) {
        if (!long_pressed) {
            move_selection(-1);
        }
        return true;
    }

    if (key == 'c' || key == 'C' || key == LV_KEY_RIGHT) {
        if (!long_pressed) {
            move_selection(1);
        }
        return true;
    }

    // F/X/Z/C are navigation aliases; none of them activates a selection.
    if (key == 'f' || key == 'F') {
        if (!long_pressed) {
            move_selection(-1);
        }
        return true;
    }

    if (key == 'x' || key == 'X') {
        if (!long_pressed) {
            move_selection(1);
        }
        return true;
    }

    if (key >= '4' && key <= '8') {
        if (!long_pressed) {
            on_action(current_screen_, static_cast<int>(key - '4'));
        }
        return true;
    }

    if (key == LV_KEY_ENTER) {
        if (!long_pressed) {
            activate_selection();
        }
        return true;
    }

    return false;
}

bool StudioApp::global_key_cb(uint32_t key, const char*, bool long_pressed, void* user_data) {
    auto* app = static_cast<StudioApp*>(user_data);
    return app && app->handle_key(key, long_pressed);
}

void StudioApp::poll_timer_cb(lv_timer_t* timer) {
    auto* app = static_cast<StudioApp*>(lv_timer_get_user_data(timer));
    if (app) {
        app->poll();
    }
}

void StudioApp::action_clicked_cb(lv_event_t* event) {
    auto* action = static_cast<Action*>(lv_event_get_user_data(event));
    if (action && action->app) {
        action->app->on_action(action->screen, action->index);
    }
}

void StudioApp::action_deleted_cb(lv_event_t* event) {
    delete static_cast<Action*>(lv_event_get_user_data(event));
}

void StudioApp::poll() {
    const bool scan_was_running = scan_process_.running();
    scan_process_.poll();
    if (scan_process_.running()) {
        // nmcli emits rows as it discovers them, so mirror wifite2's live
        // "Scanning... Found N target(s), M client(s)" status while it runs.
        const auto partial = parse_nmcli_targets(scan_process_.output());
        scan_target_count_ = partial.size();
        scan_client_count_ = 0;
    } else if (scan_was_running) {
        auto found = parse_nmcli_targets(scan_process_.output());
        targets_.clear();
        targets_.push_back(Target{});
        for (auto& target : found) {
            targets_.push_back(std::move(target));
        }
        selected_target_ = 0;
        scan_target_count_ = found.size();
        scan_client_count_ = 0;
        target_prompt_active_ = !found.empty();
        if (found.empty()) {
            toast("NO NETWORKS FOUND - CHECK ADAPTER", 2, 4200);
        } else {
            char message[64];
            std::snprintf(message, sizeof(message), "FOUND %zu NETWORKS", found.size());
            toast(message, 1);
        }
    }

    const bool run_was_running = run_process_.running();
    run_process_.poll();
    if (run_was_running && !run_process_.running()) {
        finish_run();
    }

    refresh_current();
}

} // namespace wifizero
