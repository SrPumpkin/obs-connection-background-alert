// SPDX-FileCopyrightText: 2026 SrPumpkin
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "ConnectionStateMachine.hpp"
#include "ObsOutputRef.hpp"

#include <QObject>
#include <QTimer>

namespace ocba {

class ConnectionMonitor final : public QObject {
  Q_OBJECT

public:
  explicit ConnectionMonitor(QObject *parent = nullptr);
  ~ConnectionMonitor() override;

  void setEnabled(bool enabled);
  [[nodiscard]] bool start();
  void stop();
  [[nodiscard]] bool isRunning() const noexcept;

signals:
  void visualStateChanged(ocba::VisualState state, ocba::AlertReason reasons);
  void monitoringStarted();
  void monitoringStopped();

private slots:
  void sampleOutput();

private:
  void processUpdate(const StateUpdate &update);

  static constexpr int kSampleIntervalMs = 1000;
  QTimer timer_;
  ObsOutputRef output_;
  ConnectionStateMachine stateMachine_;
  VisualState lastPublishedState_ = VisualState::Normal;
};

} // namespace ocba
