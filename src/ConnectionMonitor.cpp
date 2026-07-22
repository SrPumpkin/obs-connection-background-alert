// SPDX-FileCopyrightText: 2026 SrPumpkin
// SPDX-License-Identifier: GPL-2.0-or-later

#include "ConnectionMonitor.hpp"

#include "Logging.hpp"

#include <obs-frontend-api.h>
#include <obs.h>

#include <cstdint>

namespace ocba {

ConnectionMonitor::ConnectionMonitor(QObject *parent) : QObject(parent)
{
  timer_.setInterval(kSampleIntervalMs);
  timer_.setTimerType(Qt::CoarseTimer);
  connect(&timer_, &QTimer::timeout, this, &ConnectionMonitor::sampleOutput);
}

ConnectionMonitor::~ConnectionMonitor()
{
  stop();
}

void ConnectionMonitor::setEnabled(const bool enabled)
{
  const auto now = ConnectionStateMachine::Clock::now();
  stateMachine_.setEnabled(enabled, now);

  // A disabled plugin must not keep a strong output reference or accumulate a
  // dropped-frame baseline while monitoring is paused.
  if (!enabled) {
    stop();
    return;
  }

  if (obs_frontend_streaming_active() && !isRunning()) {
    (void)start();
  }
}

bool ConnectionMonitor::start()
{
  stop();

  // obs_frontend_get_streaming_output() returns a new strong reference. The
  // RAII wrapper releases it on every stop, failure, and unload path.
  output_.reset(obs_frontend_get_streaming_output());
  if (!output_) {
    OCBA_LOG(LOG_WARNING, "Streaming is active but the main streaming output is unavailable");
    return false;
  }

  const auto dropped = static_cast<std::uint64_t>(obs_output_get_frames_dropped(output_.get()));
  stateMachine_.startStreaming(dropped, ConnectionStateMachine::Clock::now());
  lastPublishedState_ = VisualState::Normal;
  timer_.start();
  OCBA_LOG(LOG_INFO, "Monitoring started");
  emit monitoringStarted();
  return true;
}

void ConnectionMonitor::stop()
{
  const bool wasRunning = timer_.isActive() || static_cast<bool>(output_);
  timer_.stop();
  output_.reset();
  const StateUpdate update = stateMachine_.stopStreaming(ConnectionStateMachine::Clock::now());
  processUpdate(update);
  if (wasRunning) {
    OCBA_LOG(LOG_INFO, "Monitoring stopped");
    emit monitoringStopped();
  }
}

bool ConnectionMonitor::isRunning() const noexcept
{
  return timer_.isActive() && static_cast<bool>(output_);
}

void ConnectionMonitor::sampleOutput()
{
  if (!output_) {
    stop();
    return;
  }

  ConnectionSample sample;
  sample.droppedFrames =
    static_cast<std::uint64_t>(obs_output_get_frames_dropped(output_.get()));
  sample.congestion = obs_output_get_congestion(output_.get());
  sample.reconnecting = obs_output_reconnecting(output_.get());

  processUpdate(stateMachine_.evaluate(sample, ConnectionStateMachine::Clock::now()));
}

void ConnectionMonitor::processUpdate(const StateUpdate &update)
{
  if (update.stateChanged || update.state != lastPublishedState_) {
    lastPublishedState_ = update.state;
    emit visualStateChanged(update.state, update.reasons);
  }
}

} // namespace ocba
