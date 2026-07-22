// SPDX-FileCopyrightText: 2026 SrPumpkin
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Logging.hpp"
#include "ObsVersion.hpp"
#include "PluginController.hpp"

#include <QApplication>
#include <QMainWindow>
#include <QMetaObject>
#include <QThread>

#include <memory>

#include <obs-frontend-api.h>
#include <obs-module.h>

OBS_DECLARE_MODULE()
OBS_MODULE_AUTHOR("SrPumpkin")
OBS_MODULE_USE_DEFAULT_LOCALE("obs-connection-background-alert", "en-US")

namespace {
std::unique_ptr<ocba::PluginController> controller;

bool createControllerOnGuiThread()
{
  void *rawMainWindow = obs_frontend_get_main_window();
  if (rawMainWindow == nullptr) {
    OCBA_LOG(LOG_ERROR, "obs_frontend_get_main_window() returned null");
    return false;
  }

  auto *mainWindow = static_cast<QMainWindow *>(rawMainWindow);
  controller = std::make_unique<ocba::PluginController>(mainWindow);
  if (!controller->initialize()) {
    controller.reset();
    return false;
  }
  return true;
}

void destroyControllerOnGuiThread()
{
  if (controller != nullptr) {
    controller->shutdown();
    controller.reset();
  }
}
} // namespace

MODULE_EXPORT const char *obs_module_name(void)
{
  return "OBS Connection Quality Indicator";
}

MODULE_EXPORT const char *obs_module_description(void)
{
  const char *description = obs_module_text("Plugin.Description");
  return description != nullptr ? description
                                : "Connection-quality interface indicator for OBS Studio";
}

MODULE_EXPORT bool obs_module_load(void)
{
  if (!ocba::isSupportedObsVersion()) {
    OCBA_LOG(LOG_ERROR, "OBS %s is unsupported; minimum version is %s",
             qUtf8Printable(ocba::obsVersionString()),
             qUtf8Printable(ocba::minimumObsVersionString()));
    return false;
  }

  QApplication *application = qobject_cast<QApplication *>(QCoreApplication::instance());
  if (application == nullptr) {
    OCBA_LOG(LOG_ERROR, "Qt QApplication is unavailable");
    return false;
  }

  if (QThread::currentThread() == application->thread()) {
    return createControllerOnGuiThread();
  }

  bool loaded = false;
  const bool invoked = QMetaObject::invokeMethod(
    application, [&loaded]() { loaded = createControllerOnGuiThread(); },
    Qt::BlockingQueuedConnection);
  if (!invoked) {
    OCBA_LOG(LOG_ERROR, "Could not initialize the plugin on the Qt GUI thread");
    return false;
  }
  return loaded;
}

MODULE_EXPORT void obs_module_unload(void)
{
  QApplication *application = qobject_cast<QApplication *>(QCoreApplication::instance());
  if (application != nullptr && QThread::currentThread() != application->thread()) {
    const bool invoked = QMetaObject::invokeMethod(
      application, []() { destroyControllerOnGuiThread(); }, Qt::BlockingQueuedConnection);
    if (!invoked) {
      OCBA_LOG(LOG_WARNING, "Could not marshal plugin shutdown to the Qt GUI thread");
    }
  } else {
    destroyControllerOnGuiThread();
  }
}
