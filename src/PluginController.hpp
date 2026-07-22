// SPDX-FileCopyrightText: 2026 SrPumpkin
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "BackgroundColorController.hpp"
#include "ConnectionMonitor.hpp"
#include "Settings.hpp"

#include <QPointer>
#include <QString>

#include <atomic>

#include <obs-frontend-api.h>

class QAction;
class QMainWindow;

namespace ocba {

class SettingsDialog;

class PluginController final : public QObject {
  Q_OBJECT

public:
  explicit PluginController(QMainWindow *mainWindow, QObject *parent = nullptr);
  ~PluginController() override;

  [[nodiscard]] bool initialize();
  void shutdown();

private slots:
  void openSettings();
  void applySettings(const ocba::SettingsData &data);
  void onVisualStateChanged(ocba::VisualState state, ocba::AlertReason reasons);

private:
  static void frontendEventCallback(enum obs_frontend_event event, void *privateData);
  void handleFrontendEvent(enum obs_frontend_event event);
  static QString reasonText(AlertReason reasons);

  QPointer<QMainWindow> mainWindow_;
  QPointer<QAction> toolsAction_;
  QPointer<SettingsDialog> settingsDialog_;
  Settings settings_;
  ConnectionMonitor monitor_;
  BackgroundColorController backgroundController_;
  VisualState currentVisualState_ = VisualState::Normal;
  bool callbackRegistered_ = false;
  std::atomic_bool shuttingDown_{false};
};

} // namespace ocba
