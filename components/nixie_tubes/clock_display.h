#pragma once

#include "effects.h"

// Decides what the clock shows. No hardware access: NixieTubes only passes the result on to the timer.
namespace esphome::nixie_tubes {

struct Picture {
  Digits digits;
  LitTimes lit_us;
  /// The only lit tube, or TUBE_COUNT for the normal multiplexing
  uint8_t only_tube;
};

class ClockDisplay {
 public:
  void set_time(uint8_t hour, uint8_t minute, uint8_t second, uint32_t now) {
    Digits digits;
    const uint8_t values[] = {hour, minute, second};
    for (uint8_t i = 0; i < TUBE_COUNT; i++)
      digits[i] = i % 2 == 0 ? values[i / 2] / 10 : values[i / 2] % 10;
    const bool whole_display =
        this->display_effect_ != Effect::NONE && display_effect_due(this->display_effect_interval_, minute, second);
    this->animation_.show(digits, whole_display ? this->display_effect_ : this->digit_effect_, whole_display, now);
    this->dots_on_ = second % 2 == 0;
  }
  /// The time is not known
  void clear(uint32_t now) {
    this->animation_.show(all_tubes(BLANK), Effect::NONE, false, now);
    this->dots_on_ = false;
  }

  /// From 0 (off) to 1
  void set_brightness(float brightness) { this->lit_us_ = lit_time(brightness); }
  /// Switches the tubes on or off with an animation. Call it before set_brightness(): while they fall asleep, they keep
  /// the brightness they had.
  void set_awake(bool awake, uint32_t now) {
    if (awake == this->awake_)
      return;
    // turning around in the middle of the other animation continues from there
    const uint32_t done = this->is_changing_(now) ? WAKE_MS - (now - this->change_start_) : 0;
    this->change_start_ = now - done;
    this->changing_ = true;
    this->awake_ = awake;
    this->sleep_lit_us_ = this->lit_us_;
  }
  /// Makes a tube darker than the others, from 0 to 1. Evens out differences between the tubes.
  void set_tube_scale(uint8_t tube, float scale) {
    if (tube < TUBE_COUNT)
      this->tube_scales_[tube] = scale;
  }
  /// The brightness of the dots compared to the tubes, from 0 to 1
  void set_dots_scale(float scale) { this->dots_scale_ = scale; }

  /// Every time the time changes, on the digits that change
  void set_digit_effect(Effect effect) { this->digit_effect_ = effect; }
  /// Now and then, on the whole display
  void set_display_effect(Effect effect) { this->display_effect_ = effect; }
  /// How often: see display_effect_due()
  void set_display_effect_interval(uint8_t option) { this->display_effect_interval_ = option; }

  /// Shows the same digit on all tubes and the dots all the time, to compare their brightness.
  void set_calibrating(bool calibrating) { this->calibrating_ = calibrating; }
  bool is_calibrating() const { return this->calibrating_; }

  /// Lights the tubes with full brightness, also when they are switched off. Out of range means all tubes or digits.
  void start_protection(uint8_t tube, uint8_t digit, uint32_t duration_ms, uint32_t now) {
    this->protection_.start(tube, digit, duration_ms, now);
  }
  void stop_protection() { this->protection_.stop(); }
  bool is_protecting() const { return this->protection_.is_active(); }

  Picture get_picture(uint32_t now) {
    Picture picture{this->animation_.update(now), {}, TUBE_COUNT};
    if (this->protection_.update(now)) {
      picture.digits = all_tubes(this->protection_.digit(now));
      picture.lit_us.fill(SLOT_US);
      picture.only_tube = this->protection_.tube();
      return picture;
    }
    if (this->calibrating_)
      picture.digits = all_tubes(CALIBRATION_DIGIT);
    uint16_t lit_us = this->awake_ ? this->lit_us_ : 0;
    this->changing_ = this->is_changing_(now);
    if (this->changing_) {
      const uint32_t elapsed = now - this->change_start_;
      picture.digits = wake_frame(picture.digits, this->awake_ ? elapsed : WAKE_MS - elapsed);
      if (!this->awake_)
        lit_us = this->sleep_lit_us_;
    }
    for (uint8_t i = 0; i < TUBE_COUNT; i++)
      picture.lit_us[i] = scaled_lit_time(lit_us, this->tube_scales_[i]);
    return picture;
  }
  /// The PWM level of the dots, from 0 to 1. They blink with the seconds.
  float get_dots_level() const {
    if (this->is_protecting() || !(this->awake_ || this->changing_) || !(this->dots_on_ || this->calibrating_))
      return 0.0f;
    return this->dots_scale_ * this->lit_us_ / SLOT_US;
  }
  /// The picture changes faster than the time
  bool is_animating() const { return this->animation_.is_running() || this->changing_; }

 protected:
  bool is_changing_(uint32_t now) const { return this->changing_ && now - this->change_start_ < WAKE_MS; }

  static constexpr uint8_t CALIBRATION_DIGIT = 8;

  Animation animation_;
  Protection protection_;
  Effect digit_effect_{Effect::NONE};
  Effect display_effect_{Effect::NONE};
  uint8_t display_effect_interval_{0};
  uint16_t lit_us_{0};
  uint16_t sleep_lit_us_{0};
  uint32_t change_start_{0};
  bool awake_{false};
  bool changing_{false};
  std::array<float, TUBE_COUNT> tube_scales_{1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
  float dots_scale_{1.0f};
  bool dots_on_{false};
  bool calibrating_{false};
};

/// Once per hour, in its first minute.
class HourBeep {
 public:
  bool due(uint8_t hour, uint8_t minute) {
    if (minute != 0 || hour == this->last_hour_)
      return false;
    this->last_hour_ = hour;
    return true;
  }

 protected:
  uint8_t last_hour_{255};
};

}  // namespace esphome::nixie_tubes
