// SPDX-FileCopyrightText: 2026 SrPumpkin
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <QString>

namespace ocba {

[[nodiscard]] bool isSupportedObsVersion() noexcept;
[[nodiscard]] QString obsVersionString();
[[nodiscard]] QString minimumObsVersionString();

} // namespace ocba
