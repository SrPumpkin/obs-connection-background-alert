// SPDX-FileCopyrightText: 2026 SrPumpkin
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <QColor>
#include <QString>

namespace ocba {

struct SettingsData {
  bool enabled = true;
  QColor mediumColor = QColor(QStringLiteral("#83560E"));
  QColor poorColor = QColor(QStringLiteral("#5E1D1F"));
};

class Settings final {
public:
  Settings();

  [[nodiscard]] const SettingsData &data() const noexcept;
  void setData(const SettingsData &data);

  [[nodiscard]] bool load();
  [[nodiscard]] bool save() const;
  [[nodiscard]] QString path() const;

  static SettingsData defaults();

private:
  SettingsData data_ = defaults();
  QString path_;
};

} // namespace ocba
