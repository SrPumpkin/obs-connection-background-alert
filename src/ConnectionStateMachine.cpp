// SPDX-FileCopyrightText: 2026 SrPumpkin
// SPDX-License-Identifier: GPL-2.0-or-later

#include "ConnectionStateMachine.hpp"

#include <algorithm>
#include <cmath>

namespace ocba {

ConnectionStateMachine::ConnectionStateMachine(StateMachineConfig config) : config_(config)
{
  if (!std::isfinite(config_.goodThreshold)) {
    config_.goodThreshold = 0.3333F;
  }
  if (!std::isfinite(config_.mediocreThreshold)) {
    config_.mediocreThreshold = 0.6667F;
  }
  config_.goodThreshold = std::clamp(config_.goodThreshold, 0.0F, 1.0F);
  config_.mediocreThreshold =
    std::clamp(config_.mediocreThreshold, config_.goodThreshold, 1.0F);
  config_.congestionWindowSamples =
    std::clamp(config_.congestionWindowSamples, 1U,
               static_cast<std::uint32_t>(congestionSamples_.size()));
  config_.poorRecovery = std::max(config_.poorRecovery, std::chrono::milliseconds::zero());
  config_.droppedFrameMinimumDisplay =
    std::max(config_.droppedFrameMinimumDisplay, std::chrono::milliseconds::zero());
}

void ConnectionStateMachine::setEnabled(const bool enabled, const TimePoint now)
{
  enabled_ = enabled;
  if (!enabled_) {
    resetSession(0, now);
    streaming_ = false;
  }
}

void ConnectionStateMachine::startStreaming(const std::uint64_t initialDroppedFrames,
                                            const TimePoint now)
{
  streaming_ = true;
  resetSession(initialDroppedFrames, now);
}

StateUpdate ConnectionStateMachine::evaluate(const ConnectionSample &sample, const TimePoint now)
{
  if (!enabled_ || !streaming_) {
    return transitionTo(VisualState::Normal, AlertReason::None);
  }

  AlertReason reasons = AlertReason::None;

  const bool newDroppedFrames = sample.droppedFrames > previousDroppedFrames_;
  previousDroppedFrames_ = sample.droppedFrames;

  if (newDroppedFrames) {
    reasons |= AlertReason::DroppedFrames;
    minimumPoorUntil_ = std::max(minimumPoorUntil_, now + config_.droppedFrameMinimumDisplay);
  }

  if (sample.reconnecting) {
    reasons |= AlertReason::Reconnecting;
    if (!reconnecting_) {
      resetCongestion();
    }
    reconnecting_ = true;
  } else {
    if (reconnecting_) {
      // OBS clears its congestion history when reconnecting ends. The first
      // post-reconnect sample is therefore evaluated immediately as a fresh value.
      resetCongestion();
    }
    reconnecting_ = false;
    updateCongestion(sample.congestion);
    if (congestionState_ != VisualState::Normal) {
      reasons |= AlertReason::Congestion;
    }
  }

  const bool poorNow =
    newDroppedFrames || sample.reconnecting || congestionState_ == VisualState::Poor;
  if (poorNow) {
    lastPoorAt_ = now;
    return transitionTo(VisualState::Poor, reasons);
  }

  if (state_ == VisualState::Poor) {
    const bool minimumDisplayElapsed = now >= minimumPoorUntil_;
    const bool stableLongEnough = (now - lastPoorAt_) >= config_.poorRecovery;
    if (!minimumDisplayElapsed || !stableLongEnough) {
      return {VisualState::Poor, reasons, false};
    }
  }

  if (congestionState_ == VisualState::Medium) {
    return transitionTo(VisualState::Medium, reasons);
  }

  return transitionTo(VisualState::Normal, AlertReason::None);
}

StateUpdate ConnectionStateMachine::stopStreaming(const TimePoint now)
{
  streaming_ = false;
  resetSession(0, now);
  return transitionTo(VisualState::Normal, AlertReason::None);
}

VisualState ConnectionStateMachine::state() const noexcept
{
  return state_;
}

bool ConnectionStateMachine::isStreaming() const noexcept
{
  return streaming_;
}

bool ConnectionStateMachine::isEnabled() const noexcept
{
  return enabled_;
}

std::uint64_t ConnectionStateMachine::droppedBaseline() const noexcept
{
  return previousDroppedFrames_;
}

VisualState ConnectionStateMachine::classifyCongestion(const float congestion) const noexcept
{
  if (congestion <= config_.goodThreshold) {
    return VisualState::Normal;
  }
  if (congestion <= config_.mediocreThreshold) {
    return VisualState::Medium;
  }
  return VisualState::Poor;
}

StateUpdate ConnectionStateMachine::transitionTo(const VisualState nextState,
                                                 const AlertReason reasons) noexcept
{
  const bool changed = state_ != nextState;
  state_ = nextState;
  return {state_, reasons, changed};
}

void ConnectionStateMachine::resetSession(const std::uint64_t initialDroppedFrames,
                                          const TimePoint now) noexcept
{
  state_ = VisualState::Normal;
  previousDroppedFrames_ = initialDroppedFrames;
  reconnecting_ = false;
  resetCongestion();
  lastPoorAt_ = now;
  minimumPoorUntil_ = now;
}

void ConnectionStateMachine::resetCongestion() noexcept
{
  congestionState_ = VisualState::Normal;
  firstCongestionUpdate_ = true;
  lastCongestion_ = 0.0F;
  congestionSampleCount_ = 0;
}

void ConnectionStateMachine::updateCongestion(float congestion)
{
  congestion = std::isfinite(congestion) ? std::clamp(congestion, 0.0F, 1.0F) : 0.0F;

  // Mirrors the OBS status bar behavior: rising congestion is used immediately,
  // while falling congestion is smoothed with the previous sample.
  float averaged = (congestion + lastCongestion_) * 0.5F;
  if (averaged < congestion) {
    averaged = congestion;
  }
  averaged = std::clamp(averaged, 0.0F, 1.0F);
  lastCongestion_ = congestion;

  congestionSamples_[congestionSampleCount_++] = averaged;

  // OBS applies the first reading immediately so the status indicator does not
  // remain stale for a complete averaging window.
  if (firstCongestionUpdate_) {
    congestionState_ = classifyCongestion(averaged);
    firstCongestionUpdate_ = false;
  }

  // Every completed window includes the sample that completed it. Resetting the
  // count here starts a fresh non-overlapping window, matching OBS's status-bar
  // cadence instead of evaluating the previous window one timer tick late.
  if (congestionSampleCount_ >= config_.congestionWindowSamples) {
    float total = 0.0F;
    for (std::uint32_t index = 0; index < congestionSampleCount_; ++index) {
      total += congestionSamples_[index];
    }
    congestionState_ =
      classifyCongestion(total / static_cast<float>(congestionSampleCount_));
    congestionSampleCount_ = 0;
  }
}

} // namespace ocba
