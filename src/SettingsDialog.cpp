// SPDX-FileCopyrightText: 2026 SrPumpkin
// SPDX-License-Identifier: GPL-2.0-or-later

#include "SettingsDialog.hpp"

#include <QCheckBox>
#include <QColorDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

#include <obs-module.h>

namespace ocba {
namespace {
QString text(const char *key)
{
  const char *translated = obs_module_text(key);
  return translated != nullptr ? QString::fromUtf8(translated) : QString::fromUtf8(key);
}

QWidget *makeColorRow(QLabel *&preview, QPushButton *&chooseButton, QPushButton *&resetButton,
                      QWidget *parent)
{
  auto *container = new QWidget(parent);
  preview = new QLabel(container);
  preview->setFixedSize(150, 34);
  preview->setFrameShape(QFrame::StyledPanel);

  chooseButton = new QPushButton(text("Settings.ChooseColor"), container);
  resetButton = new QPushButton(text("Settings.ResetColor"), container);

  auto *layout = new QHBoxLayout(container);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->addWidget(preview);
  layout->addWidget(chooseButton);
  layout->addWidget(resetButton);
  layout->addStretch(1);
  return container;
}
} // namespace

SettingsDialog::SettingsDialog(const SettingsData &settings, QWidget *parent) : QDialog(parent)
{
  setWindowTitle(text("Settings.Title"));
  setModal(true);
  setMinimumWidth(620);

  enabledCheckBox_ = new QCheckBox(text("Settings.Enabled"), this);

  QWidget *mediumRow =
    makeColorRow(mediumPreview_, chooseMediumButton_, resetMediumButton_, this);
  QWidget *poorRow = makeColorRow(poorPreview_, choosePoorButton_, resetPoorButton_, this);
  mediumPreview_->setAccessibleName(text("Settings.MediumColorPreview"));
  poorPreview_->setAccessibleName(text("Settings.PoorColorPreview"));

  auto *description = new QLabel(text("Settings.ShadesDescription"), this);
  description->setWordWrap(true);

  auto *form = new QFormLayout;
  form->addRow(enabledCheckBox_);
  form->addRow(text("Settings.MediumColor"), mediumRow);
  form->addRow(text("Settings.PoorColor"), poorRow);

  buttonBox_ = new QDialogButtonBox(QDialogButtonBox::Apply | QDialogButtonBox::Ok |
                                      QDialogButtonBox::Cancel,
                                    this);

  auto *layout = new QVBoxLayout(this);
  layout->addWidget(description);
  layout->addLayout(form);
  layout->addStretch(1);
  layout->addWidget(buttonBox_);

  buttonBox_->button(QDialogButtonBox::Apply)->setText(text("Common.Apply"));
  buttonBox_->button(QDialogButtonBox::Ok)->setText(text("Common.Ok"));
  buttonBox_->button(QDialogButtonBox::Cancel)->setText(text("Common.Cancel"));

  connect(chooseMediumButton_, &QPushButton::clicked, this, &SettingsDialog::chooseMediumColor);
  connect(choosePoorButton_, &QPushButton::clicked, this, &SettingsDialog::choosePoorColor);
  connect(resetMediumButton_, &QPushButton::clicked, this, &SettingsDialog::resetMediumColor);
  connect(resetPoorButton_, &QPushButton::clicked, this, &SettingsDialog::resetPoorColor);
  connect(buttonBox_->button(QDialogButtonBox::Apply), &QPushButton::clicked, this,
          &SettingsDialog::apply);
  connect(buttonBox_, &QDialogButtonBox::accepted, this, &SettingsDialog::accept);
  connect(buttonBox_, &QDialogButtonBox::rejected, this, &SettingsDialog::reject);

  setSettings(settings);
}

void SettingsDialog::setSettings(const SettingsData &settings)
{
  const SettingsData fallback = Settings::defaults();
  enabledCheckBox_->setChecked(settings.enabled);
  mediumColor_ = settings.mediumColor.isValid() ? settings.mediumColor : fallback.mediumColor;
  poorColor_ = settings.poorColor.isValid() ? settings.poorColor : fallback.poorColor;
  updatePreviews();
}

void SettingsDialog::chooseMediumColor()
{
  const QColor color =
    QColorDialog::getColor(mediumColor_, this, text("Settings.MediumColorDialogTitle"));
  if (color.isValid()) {
    mediumColor_ = color;
    updatePreviews();
  }
}

void SettingsDialog::choosePoorColor()
{
  const QColor color = QColorDialog::getColor(poorColor_, this, text("Settings.PoorColorDialogTitle"));
  if (color.isValid()) {
    poorColor_ = color;
    updatePreviews();
  }
}

void SettingsDialog::resetMediumColor()
{
  mediumColor_ = Settings::defaults().mediumColor;
  updatePreviews();
}

void SettingsDialog::resetPoorColor()
{
  poorColor_ = Settings::defaults().poorColor;
  updatePreviews();
}

void SettingsDialog::apply()
{
  emit settingsApplied(currentSettings());
}

void SettingsDialog::accept()
{
  apply();
  QDialog::accept();
}

SettingsData SettingsDialog::currentSettings() const
{
  return {enabledCheckBox_->isChecked(), mediumColor_, poorColor_};
}

void SettingsDialog::updatePreviews()
{
  updatePreview(mediumPreview_, mediumColor_);
  updatePreview(poorPreview_, poorColor_);
}

void SettingsDialog::updatePreview(QLabel *preview, const QColor &target)
{
  const QColor hsl = target.toHsl();
  const qreal hue = hsl.hslHueF() < 0.0 ? 0.0 : hsl.hslHueF();
  const qreal saturation = hsl.hslHueF() < 0.0 ? 0.0 : hsl.hslSaturationF();
  const auto shade = [hue, saturation](const qreal lightness) {
    return QColor::fromHslF(hue, saturation, lightness).name(QColor::HexRgb);
  };

  preview->setStyleSheet(
    QStringLiteral("QLabel { border: 1px solid palette(mid); "
                   "background: qlineargradient(x1:0, y1:0, x2:1, y2:0, "
                   "stop:0 %1, stop:0.25 %2, stop:0.5 %3, stop:0.75 %4, stop:1 %5); }")
      .arg(shade(0.10))
      .arg(shade(0.25))
      .arg(shade(0.45))
      .arg(shade(0.68))
      .arg(shade(0.88)));
  preview->setToolTip(target.name(QColor::HexRgb).toUpper());
}

} // namespace ocba
