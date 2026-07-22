// SPDX-FileCopyrightText: 2026 SrPumpkin
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "Settings.hpp"

#include <QDialog>

class QCheckBox;
class QDialogButtonBox;
class QLabel;
class QPushButton;

namespace ocba {

class SettingsDialog final : public QDialog {
  Q_OBJECT

public:
  explicit SettingsDialog(const SettingsData &settings, QWidget *parent = nullptr);
  void setSettings(const SettingsData &settings);

signals:
  void settingsApplied(const ocba::SettingsData &settings);

private slots:
  void chooseMediumColor();
  void choosePoorColor();
  void resetMediumColor();
  void resetPoorColor();
  void apply();
  void accept() override;

private:
  [[nodiscard]] SettingsData currentSettings() const;
  void updatePreviews();
  static void updatePreview(QLabel *preview, const QColor &target);

  QCheckBox *enabledCheckBox_ = nullptr;
  QLabel *mediumPreview_ = nullptr;
  QLabel *poorPreview_ = nullptr;
  QPushButton *chooseMediumButton_ = nullptr;
  QPushButton *choosePoorButton_ = nullptr;
  QPushButton *resetMediumButton_ = nullptr;
  QPushButton *resetPoorButton_ = nullptr;
  QDialogButtonBox *buttonBox_ = nullptr;
  QColor mediumColor_;
  QColor poorColor_;
};

} // namespace ocba
