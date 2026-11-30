/*
 * SPDX-FileCopyrightText: 2026 sinXne0
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include "lvgl.h"

#include "pty_command.h"
#include "wifite_config.h"

#include <array>
#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace app {
class AssetManager;
}

namespace viewmodel {
class BaseViewModel;
}

namespace view::widgets {
class Toast;
}

namespace wifizero {

class StudioApp {
public:
    StudioApp(viewmodel::BaseViewModel& view_model, app::AssetManager& assets, lv_display_t* display);
    ~StudioApp();

    StudioApp(const StudioApp&) = delete;
    StudioApp& operator=(const StudioApp&) = delete;

    void start();
    void poll();

private:
    enum class Screen {
        Dashboard = 0,
        Config,
        Targets,
        Live,
        Results,
        Count,
    };

    static constexpr int kScreenCount = static_cast<int>(Screen::Count);
    static constexpr int kActionCount = 5;
    static constexpr int kVisibleConfigRows = 6;
    static constexpr int kVisibleTargetRows = 6;
    static constexpr int kTargetColumns = 7;
    static constexpr int kLiveLines = 7;

    struct Action {
        StudioApp* app{nullptr};
        Screen screen{Screen::Dashboard};
        int index{0};
    };

    lv_obj_t* create_screen(Screen screen, const char* title, const char* icon);
    void add_header(lv_obj_t* root, Screen screen);
    void add_action_bar(lv_obj_t* root, Screen screen, const std::array<const char*, kActionCount>& labels);
    lv_obj_t* add_box(lv_obj_t* parent, int x, int y, int width, int height);
    lv_obj_t* add_label(lv_obj_t* parent,
                        const char* text,
                        int x,
                        int y,
                        int width,
                        int height,
                        bool right = false,
                        bool small = false);
    lv_obj_t* add_image(lv_obj_t* parent, const char* name, int x, int y, int size);
    lv_obj_t* add_table_label(lv_obj_t* parent,
                              const char* text,
                              int x,
                              int y,
                              int width,
                              bool right = false);

    void build_dashboard();
    void build_config();
    void build_targets();
    void build_live();
    void build_results();
    void build_help();
    void build_password_prompt();

    void refresh_dashboard();
    void refresh_config();
    void refresh_targets();
    void refresh_live();
    void refresh_results();
    void refresh_header();
    void refresh_current();

    void show_screen(Screen screen);
    void on_action(Screen screen, int index);
    void activate_selection();
    void move_selection(int delta);
    void toggle_help();
    void back();
    void show_password_prompt();
    void hide_password_prompt();
    void refresh_password_prompt();
    void launch_run_with_password();

    void start_scan();
    void start_run();
    void stop_run();
    void finish_run();
    void load_captures();

    void toast(const std::string& message, int tone = 0, uint32_t duration_ms = 2800);
    bool handle_key(uint32_t key, bool long_pressed);

    static bool global_key_cb(uint32_t key, const char* name, bool long_pressed, void* user_data);
    static void poll_timer_cb(lv_timer_t* timer);
    static void action_clicked_cb(lv_event_t* event);
    static void action_deleted_cb(lv_event_t* event);

    viewmodel::BaseViewModel& view_model_;
    app::AssetManager& assets_;
    lv_display_t* display_{nullptr};

    std::unique_ptr<view::widgets::Toast> toast_;
    lv_timer_t* poll_timer_{nullptr};
    lv_obj_t* help_panel_{nullptr};
    lv_obj_t* password_panel_{nullptr};
    lv_obj_t* password_value_{nullptr};
    std::string password_buffer_;
    bool awaiting_password_{false};

    std::array<lv_obj_t*, kScreenCount> screens_{};
    std::array<lv_obj_t*, kScreenCount> header_titles_{};
    std::array<lv_obj_t*, kScreenCount> header_statuses_{};
    std::array<lv_obj_t*, kScreenCount> header_icons_{};
    std::array<std::array<lv_obj_t*, kActionCount>, kScreenCount> action_buttons_{};

    std::array<lv_obj_t*, 4> dashboard_lines_{};
    lv_obj_t* dashboard_target_{nullptr};
    lv_obj_t* dashboard_banner_{nullptr};

    std::array<lv_obj_t*, kVisibleConfigRows> config_rows_{};
    std::array<std::array<lv_obj_t*, 2>, kVisibleConfigRows> config_labels_{};

    lv_obj_t* target_status_{nullptr};
    std::array<lv_obj_t*, kTargetColumns> target_header_cells_{};
    std::array<lv_obj_t*, kVisibleTargetRows> target_rows_{};
    std::array<std::array<lv_obj_t*, kTargetColumns>, kVisibleTargetRows> target_cells_{};
    size_t scan_target_count_{0};
    size_t scan_client_count_{0};
    bool target_prompt_active_{false};

    lv_obj_t* live_elapsed_{nullptr};
    lv_obj_t* live_target_{nullptr};
    lv_obj_t* live_output_{nullptr};
    size_t live_output_offset_{0};

    std::array<lv_obj_t*, 5> result_lines_{};

    std::vector<std::string> icon_paths_;
    size_t icon_path_index_{0};

    WifiteConfig config_;
    std::vector<Target> targets_{Target{}};
    int selected_field_{0};
    int selected_target_{0};

    PtyCommand scan_process_;
    PtyCommand run_process_;
    bool run_finished_handled_{true};
    std::vector<std::string> capture_files_;
    std::string demo_output_;
    Screen current_screen_{Screen::Dashboard};
};

std::string format_duration(std::chrono::milliseconds elapsed);

} // namespace wifizero
