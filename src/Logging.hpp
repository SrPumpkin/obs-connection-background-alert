// SPDX-FileCopyrightText: 2026 SrPumpkin
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <obs-module.h>

#define OCBA_LOG(level, format, ...) \
  blog(level, "[OBS Connection Quality Indicator] " format __VA_OPT__(, ) __VA_ARGS__)
