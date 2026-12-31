#include <gtest/gtest.h>

#include <random>

#include "loop_clock.h"

using namespace esphome::nixie_tubes;

/// Does random things to a clock in a random order, like a user and automations do, and checks what must always be true
class RandomClock {
 public:
  /// The display of the state: never used, switched off, or on and off like everything else
  enum class StatusDisplay { NONE, OFF, RANDOM };
  explicit RandomClock(uint32_t seed, StatusDisplay status = StatusDisplay::RANDOM)
      : random_(seed), status_random_(seed), status_(status), now_(this->random_()), change_(this->now_) {
    this->display_.set_status_display(status == StatusDisplay::RANDOM);
    this->inputs_.power_on = seed % 2 == 0;
    this->display_.set_date(24, 12, 2026);
    this->display_.set_temperature(21.6f);
    this->display_.set_pressure(1013.0f);
    this->display_.set_humidity(34.0f);
    this->tick_();
  }

  void run(uint32_t duration_ms, bool with_commands) {
    for (const uint32_t start = this->now_; this->now_ - start < duration_ms;) {
      if (with_commands && this->below_(100) == 0)
        this->do_something_();
      this->now_ += 1 + this->below_(20);
      if (this->now_ - this->change_ >= 1000) {
        this->change_ += 1000;
        this->second_of_day_ = (this->second_of_day_ + 1) % 86400;
        this->tick_();
      }
      this->display_.update_timer(this->now_);
      if (this->status_ != StatusDisplay::NONE)
        this->update_status_(with_commands);
      this->picture_ = this->display_.get_picture(this->now_);
      this->check_(this->picture_);
      if (::testing::Test::HasFailure())
        return;
    }
  }

  /// Ends everything that hides the time, and sets normal speeds. The effects and formats stay as they are.
  void calm_down() {
    this->display_.stop_timer(this->now_);
    this->display_.stop_protection(this->now_);
    this->display_.set_calibrating(false);
    this->display_.show_values("", 0, this->now_);
    this->display_.show_text("", 0, this->now_);
    this->display_.set_face(Face::TIME, this->now_);
    this->display_.set_twelve_hours(false);
    this->display_.set_leading_zero(LeadingZero::SHOW);
    this->display_.set_show_seconds(true);
    this->display_.set_effect_speed(70 + this->below_(100));
    this->display_.set_switch_speed(100);
    // a turn that is running ends after its current face
    for (int face = 0; face < FACE_COUNT; face++) {
      this->display_.set_extra_face(static_cast<Face>(face), false);
      this->display_.set_extra_face_duration(static_cast<Face>(face), 6);
    }
    this->display_.set_brightness(1.0f);
    this->display_.set_awake(true, this->now_);
    this->inputs_ = {.wifi = true, .address = 42, .set_up = true};
    // every 30 minutes at :30
    this->display_.set_display_interval(6);
    this->display_.set_display_second(30);
    this->second_of_day_ = 12 * 3600 + 5 * 60;
    this->tick_();
  }
  /// The effect ends when the second changes, so the time is right then
  void expect_the_time() {
    const uint32_t change = this->change_;
    while (this->change_ == change && !::testing::Test::HasFailure())
      this->run(1, false);
    // A change is noticed up to 20 ms late, so the clock expects the next one up to 20 ms too late. A digit effect that is shorter than
    // that and a loop can then only start with the change: it ends up to 40 ms and a loop after it.
    this->run(60, false);
    const uint32_t s = this->second_of_day_;
    EXPECT_EQ(this->display_.get_picture(this->now_).digits, digit_pairs(s / 3600, s / 60 % 60, s % 60));
  }
  void expect_the_same(const RandomClock &other) const {
    ASSERT_EQ(this->now_, other.now_);
    EXPECT_EQ(this->picture_.digits, other.picture_.digits);
    EXPECT_EQ(this->picture_.lit_us, other.picture_.lit_us);
    EXPECT_EQ(this->picture_.old_digits, other.picture_.old_digits);
    EXPECT_EQ(this->picture_.old_lit_us, other.picture_.old_lit_us);
    EXPECT_EQ(this->picture_.only_tube, other.picture_.only_tube);
    EXPECT_EQ(this->picture_.cleaning, other.picture_.cleaning);
    for (uint8_t dot = 0; dot < DOT_COUNT; dot++)
      EXPECT_EQ(this->display_.get_dot_level(dot, this->now_), other.display_.get_dot_level(dot, this->now_));
    EXPECT_EQ(this->display_.is_animating(), other.display_.is_animating());
    EXPECT_EQ(this->display_.is_busy(), other.display_.is_busy());
  }

 protected:
  uint32_t below_(uint32_t limit) { return this->random_() % limit; }
  void tick_() {
    const uint32_t s = this->second_of_day_;
    this->display_.set_time(s / 3600, s / 60 % 60, s % 60, this->now_, 1798000000 + s);
  }
  /// The Wi-Fi and Home Assistant come and go. With random numbers of its own, so that all else is the same without it.
  void update_status_(bool with_changes) {
    const uint32_t change = with_changes ? this->status_random_() % 1000 : UINT32_MAX;
    if (change < 3) {
      this->inputs_.wifi = !this->inputs_.wifi;
      this->inputs_.address = change == 0 ? NO_ADDRESS : static_cast<int16_t>(this->status_random_() % 256);
    } else if (change == 3) {
      this->inputs_.set_up = this->status_random_() % 2;
    } else if (change == 4 && this->status_ == StatusDisplay::RANDOM) {
      this->display_.set_status_display(this->status_random_() % 4 > 0);
    }
    this->display_.update_status(this->inputs_, this->now_);
  }
  void do_something_() {
    const uint32_t now = this->now_;
    ClockDisplay &display = this->display_;
    switch (this->below_(40)) {
      case 0: display.start_timer(this->below_(20), now); break;
      case 1: display.stop_timer(now); break;
      case 2: display.show_text("LEET 42", this->below_(5000), now); break;
      case 3: display.show_text("", 0, now); break;
      case 4: display.show_values("date,binary,humidity,unix_time", this->below_(3000), now); break;
      case 5: display.show_values("", 0, now); break;
      case 6: display.set_face(static_cast<Face>(this->below_(FACE_COUNT)), this->now_); break;
      case 7: display.set_extra_face(static_cast<Face>(this->below_(FACE_COUNT)), this->below_(3) > 0); break;
      case 8: display.set_digit_effect(this->random_digit_effect_()); break;
      case 9: display.set_display_effect(static_cast<Effect>(this->below_(EFFECT_COUNT))); break;
      case 10: display.set_effect_speed(10 + this->below_(400)); break;
      case 11: display.set_switch_speed(10 + this->below_(400)); break;
      case 12: display.set_awake(this->below_(2), now); break;
      case 13: display.set_brightness(this->below_(101) / 100.0f); break;
      case 14: display.set_wake_animation(static_cast<SwitchAnimation>(this->below_(SWITCH_ANIMATION_COUNT))); break;
      case 15: display.set_sleep_animation(static_cast<SwitchAnimation>(this->below_(SWITCH_ANIMATION_COUNT))); break;
      case 16: display.start_protection(this->below_(7), this->below_(11), this->below_(5000), now); break;
      case 17: display.set_calibrating(this->below_(2)); break;
      case 18:
        display.set_faces_per_turn(1 + this->below_(FACE_COUNT));
        display.set_display_second(this->below_(60));
        display.set_date_format(static_cast<DateFormat>(this->below_(2)));
        display.set_temperature_unit(static_cast<TemperatureUnit>(this->below_(2)));
        display.set_pressure_unit(static_cast<PressureUnit>(this->below_(3)));
        break;
      case 19: display.set_dots_mode(static_cast<DotsMode>(this->below_(DOTS_MODE_COUNT))); break;
      case 20:
        display.set_show_seconds(this->below_(2));
        display.set_twelve_hours(this->below_(2));
        display.set_leading_zero(static_cast<LeadingZero>(this->below_(3)));
        break;
      case 21:
        // often near its end
        display.set_countdown_target(1798000000 + (this->below_(2) ? this->below_(90000) : this->second_of_day_ + this->below_(90)));
        display.set_countdown_hundredths(this->below_(3601));
        display.set_countdown_count_up(this->below_(3) * this->below_(200));
        break;
      case 22: this->second_of_day_ = this->below_(86400); break;  // the clock is set
      case 23: display.clear(now); break;
      case 24: display.set_fade_minimum(this->below_(200)); break;
      case 25: display.set_brightness(this->below_(50) / 100.0f, (50 + this->below_(51)) / 100.0f); break;
      case 26: display.set_automatic_cleaning(this->below_(4) > 0); break;
      case 27: display.set_cleaning_prevented(this->below_(2), now); break;
      case 28: display.set_cleaning_threshold(6 + this->below_(95)); break;
      case 29: display.clean_if_neglected(this->below_(6), this->below_(10), this->below_(200), now); break;
      case 30: display.stop_protection(now); break;
      case 31: display.set_dots_duration(50 + this->below_(951)); break;
      case 34:
        display.set_dots_fade_in(this->below_(2));
        display.set_dots_fade_out(this->below_(2));
        break;
      case 36: {
        const int mode = this->below_(DOTS_MODE_COUNT + 1);
        display.set_face_dots_mode(mode == 0 ? std::nullopt : std::optional(static_cast<DotsMode>(mode - 1)));
        break;
      }
      case 37:
        display.set_candles(this->below_(3) > 0);
        display.set_candles_draft(this->below_(101));
        display.set_candles_intensity(this->below_(101));
        break;
      case 38:
        display.set_geiger(this->below_(3) > 0);
        display.set_geiger_rate(1 + this->below_(600));
        display.set_geiger_intensity(this->below_(101));
        display.set_extra_face_duration(static_cast<Face>(this->below_(FACE_COUNT)), 1 + this->below_(60));
        display.set_number(this->below_(1000000));
        display.set_number_dot(this->below_(DOT_COUNT), this->below_(2) > 0);
        break;
      case 39: display.show_random(this->below_(10), this->below_(2000), this->below_(3000), now); break;
      case 35: display.set_dots_fade_length(this->below_(1001)); break;
      case 33: display.set_ambient_interval(static_cast<AmbientEffect>(this->below_(3)), 20 + this->below_(100), now); break;
      case 32: display.set_ambient(static_cast<AmbientEffect>(this->below_(3)), this->below_(2), now); break;
    }
  }
  Effect random_digit_effect_() {
    // these are only for the whole display: they don't fit into a second
    const auto effect = static_cast<Effect>(this->below_(EFFECT_COUNT));
    return effect == Effect::DECODE || effect == Effect::RUBBER_BAND ? Effect::NONE : effect;
  }
  void check_(const Picture &picture) {
    expect_possible_pulses(picture);
    ASSERT_LE(picture.only_tube, TUBE_COUNT);
    for (uint8_t dot = 0; dot < DOT_COUNT; dot++) {
      const float level = this->display_.get_dot_level(dot, this->now_);
      ASSERT_TRUE(level >= 0.0f && level <= 1.0f) << level;
    }
    if (!this->display_.is_lit(this->now_)) {
      ASSERT_EQ(picture.lit_us, LitTimes{});
    }
  }

  std::mt19937 random_;
  std::mt19937 status_random_;
  StatusDisplay status_;
  StatusInputs inputs_;
  ClockDisplay display_;
  Picture picture_{};
  uint32_t now_;
  /// Of the second
  uint32_t change_;
  uint32_t second_of_day_{43170};
};

TEST(Random, TheTimeAlwaysComesBack) {
  for (uint32_t seed = 0; seed < 200; seed++) {
    SCOPED_TRACE(seed);
    RandomClock clock(seed);
    clock.run(60000, true);
    clock.calm_down();
    // the values of the schedule can still be on
    clock.run(20000, false);
    for (int i = 0; i < 10; i++)
      clock.expect_the_time();
    if (HasFailure())
      return;
  }
}

TEST(Random, TheDisplayOfTheStateChangesNothingWhileItIsOff) {
  for (uint32_t seed = 0; seed < 50; seed++) {
    SCOPED_TRACE(seed);
    RandomClock off(seed, RandomClock::StatusDisplay::OFF), without(seed, RandomClock::StatusDisplay::NONE);
    for (int i = 0; i < 5000; i++) {
      off.run(1, true);
      without.run(1, true);
      off.expect_the_same(without);
      if (HasFailure())
        return;
    }
  }
}
