// SPDX-FileCopyrightText: 2026 SrPumpkin
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <QColor>
#include <QPalette>
#include <QPointer>
#include <QString>
#include <QWidget>

#include <vector>

class QMainWindow;

namespace ocba {

// The legacy file/class name is retained for repository and configuration
// stability. The implementation tints the complete OBS interface.
class BackgroundColorController final : public QObject {
  Q_OBJECT

public:
  explicit BackgroundColorController(QMainWindow *mainWindow, QObject *parent = nullptr);
  ~BackgroundColorController() override;

  [[nodiscard]] bool applyAlert(const QColor &targetColor);
  void restore();
  void refreshTheme();
  [[nodiscard]] bool isApplied() const noexcept;

protected:
  bool eventFilter(QObject *watched, QEvent *event) override;

private:
  struct WidgetSnapshot {
    QPointer<QWidget> widget;
    QPalette basePalette;
    QPalette appliedPalette;
    bool hasAppliedPalette = false;
  };

  void captureBaseTheme();
  void captureExistingWidgets();
  void captureWidget(QWidget *widget);
  void applyCurrentTint();
  void applyToCapturedWidgets();
  void scheduleThemeRefresh();
  void refreshBaseTheme();
  void restoreCapturedWidgetPalettes(bool preserveExternalChanges);

  [[nodiscard]] static QPalette tintPalette(const QPalette &source, const QColor &target);
  [[nodiscard]] static QColor tintColor(const QColor &source, const QColor &target);
  [[nodiscard]] static QString tintStyleSheet(const QString &source, const QColor &target);
  [[nodiscard]] static double relativeLuminance(const QColor &color);

  QPointer<QMainWindow> mainWindow_;
  QPalette baseApplicationPalette_;
  QPalette appliedApplicationPalette_;
  QString baseApplicationStyleSheet_;
  QString appliedApplicationStyleSheet_;
  std::vector<WidgetSnapshot> widgetSnapshots_;
  QColor activeColor_;
  bool baseCaptured_ = false;
  bool applied_ = false;
  bool changingTheme_ = false;
  bool refreshPending_ = false;
};

} // namespace ocba
