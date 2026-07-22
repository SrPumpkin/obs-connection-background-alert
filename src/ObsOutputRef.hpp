// SPDX-FileCopyrightText: 2026 SrPumpkin
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <obs.h>

#include <utility>

namespace ocba {

class ObsOutputRef final {
public:
  ObsOutputRef() = default;
  explicit ObsOutputRef(obs_output_t *output) noexcept : output_(output) {}

  ~ObsOutputRef()
  {
    reset();
  }

  ObsOutputRef(const ObsOutputRef &) = delete;
  ObsOutputRef &operator=(const ObsOutputRef &) = delete;

  ObsOutputRef(ObsOutputRef &&other) noexcept : output_(std::exchange(other.output_, nullptr)) {}

  ObsOutputRef &operator=(ObsOutputRef &&other) noexcept
  {
    if (this != &other) {
      reset();
      output_ = std::exchange(other.output_, nullptr);
    }
    return *this;
  }

  void reset(obs_output_t *output = nullptr) noexcept
  {
    // The frontend getter returns a new strong reference. This wrapper guarantees
    // exactly one matching obs_output_release() on every ownership path.
    if (output_ != nullptr) {
      obs_output_release(output_);
    }
    output_ = output;
  }

  [[nodiscard]] obs_output_t *get() const noexcept { return output_; }
  [[nodiscard]] explicit operator bool() const noexcept { return output_ != nullptr; }

private:
  obs_output_t *output_ = nullptr;
};

} // namespace ocba
