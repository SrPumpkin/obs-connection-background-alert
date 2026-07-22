// SPDX-FileCopyrightText: 2026 SrPumpkin
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Settings.hpp"

#include "Logging.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

#include <obs-module.h>
#include <util/bmem.h>

namespace ocba {
namespace {
QString moduleConfigPath()
{
  char *rawPath = obs_module_config_path("settings.json");
  if (rawPath == nullptr) {
    return {};
  }
  const QString result = QString::fromUtf8(rawPath);
  bfree(rawPath);
  return result;
}

QColor readColor(const QJsonObject &object, const QString &key, const QColor &fallback)
{
  const QColor parsed(object.value(key).toString(fallback.name(QColor::HexRgb)));
  return parsed.isValid() ? parsed : fallback;
}
} // namespace

Settings::Settings() : path_(moduleConfigPath()) {}

const SettingsData &Settings::data() const noexcept
{
  return data_;
}

void Settings::setData(const SettingsData &data)
{
  data_ = data;
  const SettingsData fallback = defaults();
  if (!data_.mediumColor.isValid()) {
    data_.mediumColor = fallback.mediumColor;
  }
  if (!data_.poorColor.isValid()) {
    data_.poorColor = fallback.poorColor;
  }
}

bool Settings::load()
{
  data_ = defaults();
  if (path_.isEmpty()) {
    OCBA_LOG(LOG_WARNING, "OBS did not provide a module configuration path; defaults are used");
    return false;
  }

  QFile file(path_);
  if (!file.exists()) {
    return true;
  }
  if (!file.open(QIODevice::ReadOnly)) {
    OCBA_LOG(LOG_WARNING, "Cannot open configuration file: %s",
             qUtf8Printable(file.errorString()));
    return false;
  }

  QJsonParseError parseError;
  const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
  if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
    OCBA_LOG(LOG_WARNING, "Invalid configuration JSON; defaults are used: %s",
             qUtf8Printable(parseError.errorString()));
    return false;
  }

  const QJsonObject object = document.object();
  const SettingsData fallback = defaults();
  data_.enabled = object.value(QStringLiteral("enabled")).toBool(true);

  // Migration from 1.0.x: the previous single alertColor becomes the poor color.
  const QColor oldAlert = readColor(object, QStringLiteral("alertColor"), fallback.poorColor);
  data_.mediumColor = readColor(object, QStringLiteral("mediumColor"), fallback.mediumColor);
  data_.poorColor = readColor(object, QStringLiteral("poorColor"), oldAlert);

  // Version 1.1.2 changed only the built-in color pair. Preserve custom colors,
  // but migrate the exact previous defaults to the current requested defaults.
  const int settingsVersion = object.value(QStringLiteral("settingsVersion")).toInt(1);
  if (settingsVersion < 2) {
    if (data_.mediumColor == QColor(QStringLiteral("#D69E00"))) {
      data_.mediumColor = fallback.mediumColor;
    }
    if (data_.poorColor == QColor(QStringLiteral("#C62828"))) {
      data_.poorColor = fallback.poorColor;
    }
  }
  return true;
}

bool Settings::save() const
{
  if (path_.isEmpty()) {
    OCBA_LOG(LOG_WARNING, "Cannot save configuration because the module path is unavailable");
    return false;
  }

  const QFileInfo info(path_);
  if (!QDir().mkpath(info.absolutePath())) {
    OCBA_LOG(LOG_WARNING, "Cannot create configuration directory: %s",
             qUtf8Printable(info.absolutePath()));
    return false;
  }

  QSaveFile file(path_);
  if (!file.open(QIODevice::WriteOnly)) {
    OCBA_LOG(LOG_WARNING, "Cannot open configuration for atomic write: %s",
             qUtf8Printable(file.errorString()));
    return false;
  }

  QJsonObject object;
  object.insert(QStringLiteral("settingsVersion"), 2);
  object.insert(QStringLiteral("enabled"), data_.enabled);
  object.insert(QStringLiteral("mediumColor"),
                data_.mediumColor.name(QColor::HexRgb).toUpper());
  object.insert(QStringLiteral("poorColor"), data_.poorColor.name(QColor::HexRgb).toUpper());

  const QByteArray payload = QJsonDocument(object).toJson(QJsonDocument::Indented);
  if (file.write(payload) != payload.size()) {
    OCBA_LOG(LOG_WARNING, "Cannot write the complete configuration file: %s",
             qUtf8Printable(file.errorString()));
    file.cancelWriting();
    return false;
  }
  if (!file.commit()) {
    OCBA_LOG(LOG_WARNING, "Cannot commit configuration atomically: %s",
             qUtf8Printable(file.errorString()));
    return false;
  }
  return true;
}

QString Settings::path() const
{
  return path_;
}

SettingsData Settings::defaults()
{
  return {true, QColor(QStringLiteral("#83560E")), QColor(QStringLiteral("#5E1D1F"))};
}

} // namespace ocba
