#pragma once

#include "clock_display.h"

// Estimates the wear of the tubes from what they showed. Nothing is measured. The reasons and sources: docs/development/tube-wear.md.
namespace esphome::nixie_tubes {

/// How many hours of neglect a minute of cleaning on a single tube takes away. A guess, so it can be changed.
constexpr float DEFAULT_CLEANING_EFFECT = 6.0f;

/// Kept over restarts
struct WearState {
  /// Hours at full brightness, per tube
  std::array<double, TUBE_COUNT> lit_hours{};
  /// The hours at full brightness that the other digits of the tube are ahead, per digit
  std::array<std::array<double, 10>, TUBE_COUNT> neglect_hours{};
};

/// Hours at full brightness that came from the digit cleaning, per tube. They are part of `WearState::lit_hours` too. Not in
/// `WearState`, because a struct of another size can't be loaded: the wear counted so far would be lost.
using CleaningHours = std::array<double, TUBE_COUNT>;

/// Hours at full brightness, per digit of each tube. They add up to `WearState::lit_hours`, but only since the firmware counts
/// them. Separate for the same reason.
using DigitHours = std::array<std::array<double, 10>, TUBE_COUNT>;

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
      if (picture.digits[tube] <= 9) {
        const uint64_t lit = static_cast<uint64_t>(elapsed) * lit_part_(picture, tube);
        this->pending_[tube][picture.digits[tube]] += lit;
        if (picture.cleaning)
          this->pending_cleaning_[tube] += lit;
      }
      if (picture.old_digits[tube] <= 9)
        this->pending_[tube][picture.old_digits[tube]] += static_cast<uint64_t>(elapsed) * picture.old_lit_us[tube];
    }
    this->pending_ms_ += elapsed;
    if (this->pending_ms_ < 60000)
      return false;
    this->add_pending_();
    return true;
  }

  /// See DEFAULT_CLEANING_EFFECT. Counts from now on, and also when the time shows a digit.
  void set_cleaning_effect(float hours_per_minute) {
    // a single tube without multiplexing wears as fast as TUBE_COUNT tubes
    this->cleaning_factor_ = hours_per_minute * 60.0 / TUBE_COUNT;
  }

  const WearState &get_state() const { return this->state_; }
  void set_state(const WearState &state) { this->state_ = state; }
  const CleaningHours &get_cleaning_state() const { return this->cleaning_hours_; }
  void set_cleaning_state(const CleaningHours &hours) { this->cleaning_hours_ = hours; }
  const DigitHours &get_digit_state() const { return this->digit_hours_; }
  void set_digit_state(const DigitHours &hours) { this->digit_hours_ = hours; }

  double get_lit_hours(uint8_t tube) const { return this->state_.lit_hours[tube]; }
  double get_lit_hours(uint8_t tube, uint8_t digit) const { return this->digit_hours_[tube][digit]; }
  /// The part of the lit hours that came from the digit cleaning
  double get_cleaning_hours(uint8_t tube) const { return this->cleaning_hours_[tube]; }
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
      this->cleaning_hours_[tube] += this->pending_cleaning_[tube] / PER_HOUR;
      for (uint8_t digit = 0; digit < 10; digit++) {
        const double own = this->pending_[tube][digit] / PER_HOUR;
        this->digit_hours_[tube][digit] += own;
        double &neglect = this->state_.neglect_hours[tube][digit];
        neglect += total - own - own * this->cleaning_factor_;
        if (neglect < 0)
          neglect = 0;
      }
    }
    this->pending_ = {};
    this->pending_cleaning_ = {};
    this->pending_ms_ = 0;
  }

  /// One minute of a lit digit makes up for this many minutes in which the other digits of the tube were lit.
  double cleaning_factor_{DEFAULT_CLEANING_EFFECT * 60.0 / TUBE_COUNT};
  WearState state_;
  CleaningHours cleaning_hours_{};
  DigitHours digit_hours_{};
  /// Since the last change of the state, in ms * us per slot
  std::array<std::array<uint64_t, 10>, TUBE_COUNT> pending_{};
  std::array<uint64_t, TUBE_COUNT> pending_cleaning_{};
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
