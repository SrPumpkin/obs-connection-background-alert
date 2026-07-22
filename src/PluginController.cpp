// SPDX-FileCopyrightText: 2026 SrPumpkin
// SPDX-License-Identifier: GPL-2.0-or-later

#include "PluginController.hpp"

#include "Logging.hpp"
#include "ObsVersion.hpp"
#include "SettingsDialog.hpp"

#include <QAction>
#include <QMainWindow>
#include <QMetaObject>
#include <QStringList>

#include <obs-frontend-api.h>
#include <obs-module.h>

namespace ocba {

PluginController::PluginController(QMainWindow *mainWindow, QObject *parent)
  : QObject(parent), mainWindow_(mainWindow), monitor_(this), backgroundController_(mainWindow, this)
{
  connect(&monitor_, &ConnectionMonitor::visualStateChanged, this,
          &PluginController::onVisualStateChanged);
}

PluginController::~PluginController()
{
  shutdown();
}

bool PluginController::initialize()
{
  if (mainWindow_ == nullptr) {
    OCBA_LOG(LOG_ERROR, "OBS main window is unavailable");
    return false;
  }

  if (!settings_.load()) {
    OCBA_LOG(LOG_WARNING, "Configuration was not fully loaded; safe defaults are active");
  }
  monitor_.setEnabled(settings_.data().enabled);

  void *rawAction =
    obs_frontend_add_tools_menu_qaction(obs_module_text("Menu.ConnectionBackgroundAlert"));
  toolsAction_ = static_cast<QAction *>(rawAction);
  if (toolsAction_ == nullptr) {
    OCBA_LOG(LOG_ERROR, "Cannot add the Service/Tools menu action");
    return false;
  }
  connect(toolsAction_, &QAction::triggered, this, &PluginController::openSettings);

  obs_frontend_add_event_callback(&PluginController::frontendEventCallback, this);
  callbackRegistered_ = true;

  // The streaming-started event may already have occurred when a plugin is
  // loaded or re-enabled during an active stream.
  if (settings_.data().enabled && obs_frontend_streaming_active()) {
    (void)monitor_.start();
  }

  OCBA_LOG(LOG_INFO, "Loaded version %s by %s on OBS %s", PLUGIN_VERSION, PLUGIN_AUTHOR,
           qUtf8Printable(obsVersionString()));
  return true;
}

void PluginController::shutdown()
{
  if (shuttingDown_.exchange(true, std::memory_order_acq_rel)) {
    return;
  }

  // Stop callbacks and timers before restoring or destroying any Qt object.
  monitor_.stop();
  if (callbackRegistered_) {
    obs_frontend_remove_event_callback(&PluginController::frontendEventCallback, this);
    callbackRegistered_ = false;
  }
  disconnect(&monitor_, nullptr, this, nullptr);
  backgroundController_.restore();

  if (settingsDialog_ != nullptr) {
    settingsDialog_->close();
    delete settingsDialog_.data();
    settingsDialog_ = nullptr;
  }
  if (toolsAction_ != nullptr) {
    delete toolsAction_.data();
    toolsAction_ = nullptr;
  }

  OCBA_LOG(LOG_INFO, "Safely unloaded");
}

void PluginController::openSettings()
{
  if (settingsDialog_ == nullptr) {
    settingsDialog_ = new SettingsDialog(settings_.data(), mainWindow_);
    connect(settingsDialog_, &SettingsDialog::settingsApplied, this,
            &PluginController::applySettings);
  } else {
    settingsDialog_->setSettings(settings_.data());
  }

  settingsDialog_->show();
  settingsDialog_->raise();
  settingsDialog_->activateWindow();
}

void PluginController::applySettings(const SettingsData &data)
{
  settings_.setData(data);
  if (!settings_.save()) {
    OCBA_LOG(LOG_WARNING, "Settings are active for this session but could not be saved");
  }

  monitor_.setEnabled(data.enabled);
  if (!data.enabled) {
    currentVisualState_ = VisualState::Normal;
    backgroundController_.restore();
    return;
  }

  if (backgroundController_.isApplied()) {
    if (currentVisualState_ == VisualState::Medium) {
      (void)backgroundController_.applyAlert(data.mediumColor);
    } else if (currentVisualState_ == VisualState::Poor) {
      (void)backgroundController_.applyAlert(data.poorColor);
    }
  }
  if (obs_frontend_streaming_active() && !monitor_.isRunning()) {
    (void)monitor_.start();
  }
}

void PluginController::onVisualStateChanged(const VisualState state, const AlertReason reasons)
{
  const VisualState previous = currentVisualState_;
  currentVisualState_ = state;

  if (state == VisualState::Medium) {
    OCBA_LOG(LOG_WARNING, "Connection state %d -> Medium; reason: %s",
             static_cast<int>(previous), qUtf8Printable(reasonText(reasons)));
    (void)backgroundController_.applyAlert(settings_.data().mediumColor);
  } else if (state == VisualState::Poor) {
    OCBA_LOG(LOG_WARNING, "Connection state %d -> Poor; reason: %s",
             static_cast<int>(previous), qUtf8Printable(reasonText(reasons)));
    (void)backgroundController_.applyAlert(settings_.data().poorColor);
  } else {
    if (backgroundController_.isApplied()) {
      OCBA_LOG(LOG_INFO, "Connection state %d -> Normal", static_cast<int>(previous));
    }
    backgroundController_.restore();
  }
}

void PluginController::frontendEventCallback(const enum obs_frontend_event event, void *privateData)
{
  auto *controller = static_cast<PluginController *>(privateData);
  if (controller == nullptr || controller->shuttingDown_.load(std::memory_order_acquire)) {
    return;
  }

  // The QObject context makes Qt discard the queued functor automatically if
  // the controller is destroyed before the callback reaches the GUI thread.
  (void)QMetaObject::invokeMethod(
    controller,
    [controller, event]() {
      if (!controller->shuttingDown_.load(std::memory_order_acquire)) {
        controller->handleFrontendEvent(event);
      }
    },
    Qt::QueuedConnection);
}

void PluginController::handleFrontendEvent(const enum obs_frontend_event event)
{
  switch (event) {
  case OBS_FRONTEND_EVENT_STREAMING_STARTED:
    if (settings_.data().enabled) {
      (void)monitor_.start();
    }
    break;
  case OBS_FRONTEND_EVENT_STREAMING_STOPPED:
    monitor_.stop();
    currentVisualState_ = VisualState::Normal;
    backgroundController_.restore();
    break;
  case OBS_FRONTEND_EVENT_FINISHED_LOADING:
    if (settings_.data().enabled && obs_frontend_streaming_active() && !monitor_.isRunning()) {
      (void)monitor_.start();
    }
    break;
  case OBS_FRONTEND_EVENT_THEME_CHANGED:
    backgroundController_.refreshTheme();
    break;
  case OBS_FRONTEND_EVENT_EXIT:
    shutdown();
    break;
  default:
    break;
  }
}

QString PluginController::reasonText(const AlertReason reasons)
{
  QStringList parts;
  if (hasReason(reasons, AlertReason::Reconnecting)) {
    parts.push_back(QStringLiteral("reconnecting"));
  }
  if (hasReason(reasons, AlertReason::DroppedFrames)) {
    parts.push_back(QStringLiteral("dropped frames"));
  }
  if (hasReason(reasons, AlertReason::Congestion)) {
    parts.push_back(QStringLiteral("congestion"));
  }
  return parts.isEmpty() ? QStringLiteral("unspecified") : parts.join(QStringLiteral(", "));
}

} // namespace ocba
