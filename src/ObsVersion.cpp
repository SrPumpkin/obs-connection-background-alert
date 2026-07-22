// SPDX-FileCopyrightText: 2026 SrPumpkin
// SPDX-License-Identifier: GPL-2.0-or-later

#include "ObsVersion.hpp"

#include <obs.h>

#include <cstdint>

namespace ocba {
namespace {
constexpr std::uint32_t semanticVersion(const std::uint32_t major, const std::uint32_t minor,
                                        const std::uint32_t patch) noexcept
{
  return (major << 24U) | (minor << 16U) | patch;
}
} // namespace

bool isSupportedObsVersion() noexcept
{
  return obs_get_version() >= semanticVersion(OBS_MINIMUM_VERSION_MAJOR, OBS_MINIMUM_VERSION_MINOR,
                                               OBS_MINIMUM_VERSION_PATCH);
}

QString obsVersionString()
{
  const char *version = obs_get_version_string();
  return version != nullptr ? QString::fromUtf8(version) : QStringLiteral("unknown");
}

QString minimumObsVersionString()
{
  return QStringLiteral("%1.%2.%3")
    .arg(OBS_MINIMUM_VERSION_MAJOR)
    .arg(OBS_MINIMUM_VERSION_MINOR)
    .arg(OBS_MINIMUM_VERSION_PATCH);
}

} // namespace ocba
