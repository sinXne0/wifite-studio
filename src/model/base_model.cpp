/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#include "base_model.h"

namespace model {

const char* BaseModel::app_title() const {
    return "Wifite Studio";
}

const char* BaseModel::greeting() const {
    return "Authorized networks only";
}

bool BaseModel::dark_mode() const {
    return true;
}

void BaseModel::set_dark_mode(bool enabled) {
    (void)enabled;
}

void BaseModel::toggle_dark_mode() {
    // No-op: dark mode is locked for this app.
}

AppPage BaseModel::current_page() const {
    return current_page_;
}


void BaseModel::set_current_page(AppPage page) {
    current_page_ = page;
}

void BaseModel::toggle_page() {
    current_page_ = current_page_ == AppPage::Apple ? AppPage::Butter : AppPage::Apple;
}

} // namespace model
