#pragma once

#include <gtest/gtest.h>

#include "tube_wear.h"

namespace esphome::nixie_tubes {

/// How many options there are, so that no test leaves out a new one
constexpr int EFFECT_COUNT = static_cast<int>(Effect::FLIP_STAGGERED) + 1;
constexpr int SWITCH_ANIMATION_COUNT = static_cast<int>(SwitchAnimation::FLIP_STAGGERED) + 1;
constexpr int FACE_COUNT = static_cast<int>(Face::NUMBER) + 1;
constexpr int DOTS_MODE_COUNT = static_cast<int>(DotsMode::BLIP) + 1;

inline void expect_possible_pulses(const Picture &picture) {
  for (uint8_t i = 0; i < TUBE_COUNT; i++) {
    ASSERT_LE(picture.digits[i], BLANK);
    ASSERT_LE(picture.old_digits[i], BLANK);
    ASSERT_LE(picture.lit_us[i] + picture.old_lit_us[i], SLOT_US);
    for (const uint16_t lit_us : {picture.lit_us[i], picture.old_lit_us[i]})
      ASSERT_TRUE(lit_us == 0 || lit_us >= MIN_PULSE_US) << lit_us;
  }
}

/// The display and the wear in the order of the real loop: every 20 ms the interval of clock.yaml, and NixieTubes::loop() more
/// often. Checks every picture. The milliseconds wrap around after 5 s.
class LoopClock {
 public:
  /// Awake and steady, `into_second` ms after the start of the second. It has seen a change of the second before.
  explicit LoopClock(uint32_t second_of_day, uint32_t into_second = 0) : elapsed_ms_((second_of_day + 86399) * 1000ULL + into_second) {
    this->display.set_awake(true, this->now - 60000);
    this->display.get_picture(this->now);
    this->display.set_brightness(1.0f);
    this->run(1000);
  }
  /// `check` is called after every picture
  template<typename Check> void run(uint32_t duration, Check check) {
    for (uint32_t t = 0; t < duration && !::testing::Test::HasFailure(); t += 10) {
      this->now += 10;
      this->elapsed_ms_ += 10;
      this->odd_ = !this->odd_;
      if (!this->odd_)
        this->interval_();
      this->loop_();
      check();
    }
  }
  void run(uint32_t duration) {
    this->run(duration, [] {});
  }
  /// Of the last interval
  Digits get_time() const { return this->time_digits_(this->shown_second_); }
  Digits get_next_time() const { return this->time_digits_((this->shown_second_ + 1) % 86400); }
  uint32_t into_second() const { return this->elapsed_ms_ % 1000; }

  ClockDisplay display;
  TubeWear wear;
  Picture picture{};
  std::array<float, DOT_COUNT> dots{};
  uint32_t now{0U - 6000};
  bool twelve_hours{false};
  LeadingZero leading_zero{LeadingZero::AUTOMATIC};
  bool show_seconds{true};

 protected:
  Digits time_digits_(uint32_t second) const {
    uint32_t hour = second / 3600;
    if (this->twelve_hours)
      hour = hour % 12 == 0 ? 12 : hour % 12;
    Digits digits = digit_pairs(hour, second / 60 % 60, second % 60);
    if (digits[0] == 0 && (this->leading_zero == LeadingZero::HIDE || (this->leading_zero == LeadingZero::AUTOMATIC && this->twelve_hours)))
      digits[0] = BLANK;
    if (!this->show_seconds)
      digits[4] = digits[5] = BLANK;
    return digits;
  }
  void interval_() {
    const uint32_t s = this->shown_second_ = this->elapsed_ms_ / 1000 % 86400;
    this->display.set_time(s / 3600, s / 60 % 60, s % 60, this->now, 1798000000 + s);
    this->display.update_timer(this->now);
    this->display.update_status({.wifi = true, .address = 42, .set_up = true}, this->now);
  }
  void loop_() {
    this->picture = this->display.get_picture(this->now);
    this->dots = {this->display.get_dot_level(0, this->now), this->display.get_dot_level(1, this->now)};
    this->wear.update(this->picture, this->now);
    expect_possible_pulses(this->picture);
    for (const float level : this->dots)
      ASSERT_TRUE(level >= 0.0f && level <= 1.0f) << level;
  }

  uint64_t elapsed_ms_;
  uint32_t shown_second_{0};
  bool odd_{false};
};

}  // namespace esphome::nixie_tubes
