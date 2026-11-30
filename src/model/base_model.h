/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

namespace model {

enum class AppPage {
    Apple  = 0,
    Butter = 1,
};

class BaseModel {
public:
    const char* app_title() const;
    const char* greeting() const;

    // Wifite Studio is intentionally always dark; these methods remain as
    // stable view-model hooks but cannot expose a light theme.
    bool dark_mode() const;
    void set_dark_mode(bool enabled);
    void toggle_dark_mode();

    AppPage current_page() const;
    void set_current_page(AppPage page);
    void toggle_page();

private:
    AppPage current_page_ = AppPage::Apple;
};

} // namespace model
