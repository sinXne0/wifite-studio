/*
 * SPDX-FileCopyrightText: 2026 sinXne0
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include "wifite_config.h"

#include <string>
#include <vector>

namespace wifizero {

std::vector<Target> parse_nmcli_targets(const std::string& output);

} // namespace wifizero
