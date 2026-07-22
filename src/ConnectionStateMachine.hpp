// SPDX-FileCopyrightText: 2026 SrPumpkin
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <array>
#include <chrono>
#include <cstdint>

namespace ocba {

enum class VisualState : std::uint8_t {
  Normal,
  Medium,
  Poor,
};

enum class AlertReason : std::uint8_t {
  None = 0,
  DroppedFrames = 1U << 0U,
  Congestion = 1U << 1U,
  Reconnecting = 1U << 2U,
};

constexpr AlertReason operator|(AlertReason lhs, AlertReason rhs) noexcept
{
  return static_cast<AlertReason>(static_cast<std::uint8_t>(lhs) |
                                  static_cast<std::uint8_t>(rhs));
}

constexpr AlertReason &operator|=(AlertReason &lhs, AlertReason rhs) noexcept
{
  lhs = lhs | rhs;
  return lhs;
}

constexpr bool hasReason(AlertReason value, AlertReason reason) noexcept
{
  return (static_cast<std::uint8_t>(value) & static_cast<std::uint8_t>(reason)) != 0U;
}

struct ConnectionSample {
  std::uint64_t droppedFrames = 0;
  float congestion = 0.0F;
  bool reconnecting = false;
};

struct StateMachineConfig {
  // OBS 32.x: good <= 0.3333, mediocre <= 0.6667, bad > 0.6667.
  float goodThreshold = 0.3333F;
  float mediocreThreshold = 0.6667F;
  std::uint32_t congestionWindowSamples = 4;
  std::chrono::milliseconds poorRecovery = std::chrono::seconds(4);
  std::chrono::milliseconds droppedFrameMinimumDisplay = std::chrono::seconds(3);
};

struct StateUpdate {
  VisualState state = VisualState::Normal;
  AlertReason reasons = AlertReason::None;
  bool stateChanged = false;
};

class ConnectionStateMachine final {
public:
  using Clock = std::chrono::steady_clock;
  using TimePoint = Clock::time_point;

  explicit ConnectionStateMachine(StateMachineConfig config = {});

  void setEnabled(bool enabled, TimePoint now);
  void startStreaming(std::uint64_t initialDroppedFrames, TimePoint now);
  StateUpdate evaluate(const ConnectionSample &sample, TimePoint now);
  StateUpdate stopStreaming(TimePoint now);

  [[nodiscard]] VisualState state() const noexcept;
  [[nodiscard]] bool isStreaming() const noexcept;
  [[nodiscard]] bool isEnabled() const noexcept;
  [[nodiscard]] std::uint64_t droppedBaseline() const noexcept;

private:
  [[nodiscard]] VisualState classifyCongestion(float congestion) const noexcept;
  [[nodiscard]] StateUpdate transitionTo(VisualState nextState, AlertReason reasons) noexcept;
  void resetSession(std::uint64_t initialDroppedFrames, TimePoint now) noexcept;
  void resetCongestion() noexcept;
  void updateCongestion(float congestion);

  StateMachineConfig config_;
  VisualState state_ = VisualState::Normal;
  VisualState congestionState_ = VisualState::Normal;
  bool enabled_ = true;
  bool streaming_ = false;
  bool reconnecting_ = false;
  bool firstCongestionUpdate_ = true;
  std::uint64_t previousDroppedFrames_ = 0;
  float lastCongestion_ = 0.0F;
  std::array<float, 32> congestionSamples_{};
  std::uint32_t congestionSampleCount_ = 0;
  TimePoint lastPoorAt_{};
  TimePoint minimumPoorUntil_{};
};

} // namespace ocba
