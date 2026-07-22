// SPDX-FileCopyrightText: 2026 SrPumpkin
// SPDX-License-Identifier: GPL-2.0-or-later

#include "ConnectionStateMachine.hpp"

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <string_view>

namespace {
using namespace std::chrono_literals;
using ocba::AlertReason;
using ocba::ConnectionSample;
using ocba::ConnectionStateMachine;
using ocba::StateMachineConfig;
using ocba::VisualState;

[[noreturn]] void fail(const std::string_view message)
{
  std::cerr << "FAILED: " << message << '\n';
  std::exit(EXIT_FAILURE);
}

void expect(const bool condition, const std::string_view message)
{
  if (!condition) {
    fail(message);
  }
}

ConnectionStateMachine makeMachine()
{
  StateMachineConfig config;
  config.poorRecovery = 4s;
  config.droppedFrameMinimumDisplay = 3s;
  config.congestionWindowSamples = 4;
  return ConnectionStateMachine(config);
}

void testThresholds()
{
  const auto start = ConnectionStateMachine::TimePoint{};

  auto normal = makeMachine();
  normal.startStreaming(0, start);
  expect(normal.evaluate({0, 0.3333F, false}, start).state == VisualState::Normal,
         "0.3333 must be normal");

  auto medium = makeMachine();
  medium.startStreaming(0, start);
  const auto mediumUpdate = medium.evaluate({0, 0.3334F, false}, start);
  expect(mediumUpdate.state == VisualState::Medium, "0.3334 must be medium");
  expect(ocba::hasReason(mediumUpdate.reasons, AlertReason::Congestion),
         "medium state must report congestion");

  auto upperMedium = makeMachine();
  upperMedium.startStreaming(0, start);
  expect(upperMedium.evaluate({0, 0.6667F, false}, start).state == VisualState::Medium,
         "0.6667 must be medium");

  auto poor = makeMachine();
  poor.startStreaming(0, start);
  expect(poor.evaluate({0, 0.6668F, false}, start).state == VisualState::Poor,
         "0.6668 must be poor");
}

void testCompletedWindowIncludesCurrentSample()
{
  const auto start = ConnectionStateMachine::TimePoint{};
  auto machine = makeMachine();
  machine.startStreaming(0, start);

  expect(machine.evaluate({0, 0.0F, false}, start).state == VisualState::Normal,
         "first zero sample must be normal");
  expect(machine.evaluate({0, 0.8F, false}, start + 1s).state == VisualState::Normal,
         "window must not update after two samples");
  expect(machine.evaluate({0, 0.8F, false}, start + 2s).state == VisualState::Normal,
         "window must not update after three samples");
  expect(machine.evaluate({0, 0.8F, false}, start + 3s).state == VisualState::Medium,
         "the fourth sample must complete and update the four-sample window");
}

void testReconnectClearsCongestionHistory()
{
  const auto start = ConnectionStateMachine::TimePoint{};
  auto machine = makeMachine();
  machine.startStreaming(0, start);

  expect(machine.evaluate({0, 0.5F, false}, start).state == VisualState::Medium,
         "pre-reconnect sample must be medium");
  const auto reconnect = machine.evaluate({0, 1.0F, true}, start + 1s);
  expect(reconnect.state == VisualState::Poor, "reconnecting must be poor");
  expect(ocba::hasReason(reconnect.reasons, AlertReason::Reconnecting),
         "reconnecting reason must be present");

  // The first value after reconnect is treated as a fresh congestion value.
  expect(machine.evaluate({0, 0.0F, false}, start + 2s).state == VisualState::Poor,
         "poor recovery hold must remain active immediately after reconnect");
  expect(machine.evaluate({0, 0.0F, false}, start + 6s).state == VisualState::Normal,
         "stale pre-reconnect congestion must not survive the recovery hold");
}

void testDroppedFramesAndRecovery()
{
  const auto start = ConnectionStateMachine::TimePoint{};
  auto machine = makeMachine();
  machine.startStreaming(10, start);

  const auto dropped = machine.evaluate({11, 0.0F, false}, start + 1s);
  expect(dropped.state == VisualState::Poor, "new dropped frames must produce poor state");
  expect(ocba::hasReason(dropped.reasons, AlertReason::DroppedFrames),
         "dropped-frame reason must be present");
  expect(machine.evaluate({11, 0.0F, false}, start + 4s).state == VisualState::Poor,
         "poor recovery must hold for four seconds");
  expect(machine.evaluate({11, 0.0F, false}, start + 5s).state == VisualState::Normal,
         "state must recover after the hold expires");
}


void testInputSanitization()
{
  const auto start = ConnectionStateMachine::TimePoint{};

  auto nonFinite = makeMachine();
  nonFinite.startStreaming(0, start);
  expect(nonFinite.evaluate({0, std::numeric_limits<float>::quiet_NaN(), false}, start).state ==
           VisualState::Normal,
         "non-finite congestion must fall back to normal");

  auto negative = makeMachine();
  negative.startStreaming(0, start);
  expect(negative.evaluate({0, -1.0F, false}, start).state == VisualState::Normal,
         "negative congestion must clamp to normal");

  auto excessive = makeMachine();
  excessive.startStreaming(0, start);
  expect(excessive.evaluate({0, 2.0F, false}, start).state == VisualState::Poor,
         "congestion above one must clamp to poor");
}

void testDroppedCounterResetDoesNotFalseTrigger()
{
  const auto start = ConnectionStateMachine::TimePoint{};
  auto machine = makeMachine();
  machine.startStreaming(100, start);

  expect(machine.evaluate({0, 0.0F, false}, start + 1s).state == VisualState::Normal,
         "a reset dropped-frame counter must not be treated as a new drop");
  expect(machine.droppedBaseline() == 0, "the reset counter must become the new baseline");

  const auto newDrop = machine.evaluate({1, 0.0F, false}, start + 2s);
  expect(newDrop.state == VisualState::Poor,
         "an increase after a counter reset must still be detected");
  expect(ocba::hasReason(newDrop.reasons, AlertReason::DroppedFrames),
         "the post-reset increase must report the dropped-frame reason");
}

void testConfigurationSanitization()
{
  StateMachineConfig config;
  config.goodThreshold = 0.9F;
  config.mediocreThreshold = 0.1F;
  config.congestionWindowSamples = 0;
  config.poorRecovery = -1s;
  config.droppedFrameMinimumDisplay = -1s;

  ConnectionStateMachine machine(config);
  const auto start = ConnectionStateMachine::TimePoint{};
  machine.startStreaming(0, start);
  expect(machine.evaluate({0, 0.5F, false}, start).state == VisualState::Normal,
         "sanitized thresholds must remain ordered");
}

void testDisableAndStopRestoreNormal()
{
  const auto start = ConnectionStateMachine::TimePoint{};
  auto machine = makeMachine();
  machine.startStreaming(0, start);
  expect(machine.evaluate({0, 1.0F, false}, start).state == VisualState::Poor,
         "setup must enter poor state");

  machine.setEnabled(false, start + 1s);
  expect(machine.state() == VisualState::Normal, "disabling must reset state");
  expect(!machine.isStreaming(), "disabling must stop the session");

  machine.setEnabled(true, start + 2s);
  machine.startStreaming(0, start + 2s);
  expect(machine.stopStreaming(start + 3s).state == VisualState::Normal,
         "stopping a stream must restore normal state");
}
} // namespace

int main()
{
  testThresholds();
  testCompletedWindowIncludesCurrentSample();
  testReconnectClearsCongestionHistory();
  testDroppedFramesAndRecovery();
  testInputSanitization();
  testDroppedCounterResetDoesNotFalseTrigger();
  testConfigurationSanitization();
  testDisableAndStopRestoreNormal();
  std::cout << "All connection-state-machine tests passed.\n";
  return EXIT_SUCCESS;
}
