#pragma once

#include "clock_display.h"

// Estimates the wear of the tubes from what they showed. Nothing is measured. The reasons and sources: docs/development/tube-wear.md.
namespace esphome::nixie_tubes {

/// One minute of a lit digit makes up for this many minutes in which the other digits of the tube were lit.
constexpr double CLEANING_FACTOR = 60.0;

/// Kept over restarts
struct WearState {
  /// Hours at full brightness, per tube
  std::array<double, TUBE_COUNT> lit_hours{};
  /// The hours at full brightness that the other digits of the tube are ahead, per digit
  std::array<std::array<double, 10>, TUBE_COUNT> neglect_hours{};
};

struct TubeDigit {
  uint8_t tube;
  uint8_t digit;
};

class TubeWear {
 public:
  /// Counts the time since the last call for `picture`. Returns true about once per minute, when the state has changed.
  bool update(const Picture &picture, uint32_t now) {
    const uint32_t elapsed = now - this->last_update_;
    this->last_update_ = now;
    for (uint8_t tube = 0; tube < TUBE_COUNT; tube++) {
      if (picture.digits[tube] <= 9)
        this->pending_[tube][picture.digits[tube]] += static_cast<uint64_t>(elapsed) * lit_part_(picture, tube);
      if (picture.old_digits[tube] <= 9)
        this->pending_[tube][picture.old_digits[tube]] += static_cast<uint64_t>(elapsed) * picture.old_lit_us[tube];
    }
    this->pending_ms_ += elapsed;
    if (this->pending_ms_ < 60000)
      return false;
    this->add_pending_();
    return true;
  }

  const WearState &get_state() const { return this->state_; }
  void set_state(const WearState &state) { this->state_ = state; }

  double get_lit_hours(uint8_t tube) const { return this->state_.lit_hours[tube]; }
  double get_neglect_hours(uint8_t tube, uint8_t digit) const { return this->state_.neglect_hours[tube][digit]; }
  /// The most neglected digit of a tube. The lowest one if there are several.
  uint8_t get_most_neglected_digit(uint8_t tube) const {
    uint8_t worst = 0;
    for (uint8_t digit = 1; digit < 10; digit++) {
      if (this->get_neglect_hours(tube, digit) > this->get_neglect_hours(tube, worst))
        worst = digit;
    }
    return worst;
  }
  double get_neglect_hours(uint8_t tube) const {
    return this->get_neglect_hours(tube, this->get_most_neglected_digit(tube));
  }
  TubeDigit get_most_neglected() const {
    uint8_t worst = 0;
    for (uint8_t tube = 1; tube < TUBE_COUNT; tube++) {
      if (this->get_neglect_hours(tube) > this->get_neglect_hours(worst))
        worst = tube;
    }
    return {worst, this->get_most_neglected_digit(worst)};
  }

 protected:
  /// In us per slot. A single tube without multiplexing is lit in the slots of all tubes.
  static uint32_t lit_part_(const Picture &picture, uint8_t tube) {
    if (picture.only_tube >= TUBE_COUNT)
      return picture.lit_us[tube];
    return picture.only_tube == tube ? SLOT_US * TUBE_COUNT : 0;
  }
  void add_pending_() {
    constexpr double PER_HOUR = 3600000.0 * SLOT_US;
    for (uint8_t tube = 0; tube < TUBE_COUNT; tube++) {
      double total = 0;
      for (uint64_t pending : this->pending_[tube])
        total += pending / PER_HOUR;
      this->state_.lit_hours[tube] += total;
      for (uint8_t digit = 0; digit < 10; digit++) {
        const double own = this->pending_[tube][digit] / PER_HOUR;
        double &neglect = this->state_.neglect_hours[tube][digit];
        neglect += total - own - own * CLEANING_FACTOR;
        if (neglect < 0)
          neglect = 0;
      }
    }
    this->pending_ = {};
    this->pending_ms_ = 0;
  }

  WearState state_;
  /// Since the last change of the state, in ms * us per slot
  std::array<std::array<uint64_t, 10>, TUBE_COUNT> pending_{};
  uint32_t pending_ms_{0};
  uint32_t last_update_{0};
};

/// Hours at full brightness, per dot. A dot has nothing to neglect: all of it is lit at once.
using DotHours = std::array<double, DOT_COUNT>;

class DotWear {
 public:
  /// Counts the time since the last call for these levels, from 0 to 1
  void update(const std::array<float, DOT_COUNT> &levels, uint32_t now) {
    const uint32_t elapsed = now - this->last_update_;
    this->last_update_ = now;
    for (uint8_t dot = 0; dot < DOT_COUNT; dot++)
      this->hours_[dot] += static_cast<double>(levels[dot]) * elapsed / 3600000.0;
  }
  const DotHours &get_state() const { return this->hours_; }
  void set_state(const DotHours &hours) { this->hours_ = hours; }
  double get_lit_hours(uint8_t dot) const { return this->hours_[dot]; }

 protected:
  DotHours hours_{};
  uint32_t last_update_{0};
};

}  // namespace esphome::nixie_tubes
