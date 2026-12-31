#include "loop_clock.h"

// The options that the original firmware doesn't have, with every start time against the change of the second and at every speed
using namespace esphome::nixie_tubes;

constexpr uint32_t at(uint32_t hour, uint32_t minute, uint32_t second) { return hour * 3600 + minute * 60 + second; }

/// Text needs a name of the tests that ctest can use
static std::string speed_name(const ::testing::TestParamInfo<int> &info) { return std::to_string(info.param); }

struct Format {
  bool twelve_hours, show_seconds;
  LeadingZero leading_zero;
};
constexpr Format FORMATS[] = {{false, true, LeadingZero::AUTOMATIC}, {true, true, LeadingZero::AUTOMATIC}, {false, false, LeadingZero::HIDE},
                              {true, false, LeadingZero::SHOW},      {false, true, LeadingZero::HIDE}};
static void set_format(LoopClock &clock, const Format &format) {
  clock.twelve_hours = format.twelve_hours;
  clock.show_seconds = format.show_seconds;
  clock.leading_zero = format.leading_zero;
  clock.display.set_leading_zero(format.leading_zero);
  clock.display.set_twelve_hours(format.twelve_hours);
  clock.display.set_show_seconds(format.show_seconds);
}

constexpr Effect DIGIT_EFFECTS[] = {Effect::NONE,      Effect::FLIP_ALL, Effect::FLIP_SEQUENCE, Effect::FADE,
                                    Effect::CROSSFADE, Effect::GLOW,     Effect::CATHODE_ORDER, Effect::ODOMETER,
                                    Effect::FLIP_STAGGERED};

/// The parameter is the speed in percent
class DigitEffect : public ::testing::TestWithParam<int> {};
INSTANTIATE_TEST_SUITE_P(Speeds, DigitEffect, ::testing::Values(50, 55, 75, 100, 150, 200), speed_name);

TEST_P(DigitEffect, EndsWithTheChangeOfTheSecond) {
  // the seconds before a change
  constexpr uint32_t TIMES[] = {at(23, 59, 58), at(12, 59, 58), at(9, 59, 58), at(19, 59, 58), at(12, 34, 48), at(0, 0, 4), at(12, 9, 58)};
  for (const Effect effect : {Effect::CATHODE_ORDER, Effect::ODOMETER}) {
    for (const uint32_t time : TIMES) {
      for (const Format &format : FORMATS) {
        // the clock notices the change at once, or 10 ms later
        for (const uint32_t into_second : {100, 110}) {
          SCOPED_TRACE(::testing::Message() << int(effect) << " " << time << " " << into_second);
          LoopClock clock(time, into_second);
          set_format(clock, format);
          clock.run(100);
          clock.display.set_digit_effect(effect);
          clock.display.set_effect_speed(GetParam());
          Digits last = clock.get_time();
          bool fits = true;
          clock.run(4000, [&] {
            if (clock.into_second() == 30) {
              // it goes on over the change if it doesn't fit into the second
              const bool did_fit = fits;
              fits = changed_digits_duration(effect, last, clock.get_time()) * 100 / GetParam() <= 1000;
              last = clock.get_time();
              EXPECT_TRUE(!fits || !did_fit || clock.picture.digits == last);
            } else if (clock.into_second() == 990 && !fits) {
              EXPECT_TRUE(clock.display.is_animating());
            }
          });
          clock.run(1000);
          if (HasFailure())
            return;
        }
      }
    }
  }
}

TEST_P(DigitEffect, CanStartAtAnyTime) {
  for (const Effect effect : {Effect::CATHODE_ORDER, Effect::ODOMETER}) {
    for (uint32_t start = 0; start < 1000; start += 10) {
      SCOPED_TRACE(::testing::Message() << int(effect) << " " << start);
      LoopClock clock(at(12, 34, 27), start);
      clock.display.set_digit_effect(effect);
      clock.display.set_effect_speed(GetParam());
      // another format, and a text that goes to other digits and dark tubes and then gives way to the time
      switch (start / 10 % 3) {
        case 0: set_format(clock, FORMATS[start / 30 % 5]); break;
        case 1: clock.display.show_text("90 5", 300, clock.now); break;
        default:
          clock.display.show_text("90 5", 0, clock.now);
          clock.run(100);
          clock.display.show_text("  1234", 1500, clock.now);
          break;
      }
      clock.run(3500);
      int right = 0;
      clock.run(2000, [&] { right += clock.into_second() == 30 && clock.picture.digits == clock.get_time(); });
      ASSERT_EQ(right, 2);
    }
  }
}

TEST_P(DigitEffect, WorksWithFacesTheTimerAndTheCountdown) {
  for (const Effect effect : {Effect::CATHODE_ORDER, Effect::ODOMETER}) {
    for (const Face face : {Face::COUNTDOWN, Face::SECONDS_LEFT, Face::UNIX, Face::BINARY, Face::COUNT_UP, Face::PERCENT, Face::TIME}) {
      SCOPED_TRACE(::testing::Message() << int(effect) << " " << int(face));
      const uint32_t second = at(16, 39, 58), timestamp = 1798000000 + second;
      LoopClock clock(second, 500), plain(second, 500);
      for (LoopClock *each : {&clock, &plain}) {
        each->display.set_digit_effect(each == &clock ? effect : Effect::NONE);
        each->display.set_effect_speed(GetParam());
        // over 1:00:00
        each->display.set_countdown_target(timestamp + 3602);
        each->display.set_count_up_start(timestamp - 3597);
        each->display.set_face(face, each->now);
        each->run(20);
        if (face == Face::TIME)
          each->display.start_timer(3602, each->now);
      }
      int same = 0;
      for (int i = 0; i < 700; i++) {
        clock.run(10);
        plain.run(10);
        // once in the second: the effect is over
        const uint32_t since_change = face == Face::TIME ? (clock.into_second() + 1000 - 520) % 1000 : clock.into_second();
        same += since_change == 30 && clock.picture.digits == plain.picture.digits;
      }
      // The first effect can be late. The slow odometer doesn't fit when all digits change.
      EXPECT_GE(same, effect == Effect::ODOMETER && GetParam() < 60 ? 4 : 6);
    }
  }
}

/// The nixie effects. The parameter is the speed in percent.
class NixieEffect : public ::testing::TestWithParam<int> {};
INSTANTIATE_TEST_SUITE_P(Speeds, NixieEffect, ::testing::Values(50, 55, 75, 100, 150, 200), speed_name);

TEST_P(NixieEffect, PlaysOverTheRunningTimeAlsoWithoutADigitEffect) {
  Speed speed;
  speed.set_percent(GetParam());
  for (const Effect effect : {Effect::DECODE, Effect::RUBBER_BAND}) {
    for (const Format &format : FORMATS) {
      for (const uint32_t into_second : {900, 910}) {
        SCOPED_TRACE(::testing::Message() << int(effect) << " " << into_second);
        LoopClock clock(at(15, 59, 29), into_second);
        set_format(clock, format);
        clock.display.set_display_effect(effect);
        clock.display.set_effect_speed(GetParam());
        // the interval that sees the change
        clock.run(100);
        const uint32_t start = clock.now;
        ASSERT_TRUE(clock.display.is_animating());
        clock.run(3000, [&] {
          const Digits time = clock.get_time();
          Digits expected;
          const bool over = effect_frame(effect, true, time, time, speed.to_normal(clock.now - start), expected, scramble(start));
          EXPECT_EQ(clock.picture.digits, expected) << clock.now - start;
          EXPECT_EQ(clock.display.is_animating(), !over);
        });
      }
    }
  }
}

TEST_P(NixieEffect, WorksWithEveryDigitEffectAndFace) {
  for (const Effect effect : {Effect::DECODE, Effect::RUBBER_BAND}) {
    for (const Effect digit_effect : DIGIT_EFFECTS) {
      for (const Face face : {Face::TIME, Face::UNIX, Face::PERCENT}) {
        SCOPED_TRACE(::testing::Message() << int(effect) << " " << int(digit_effect) << " " << int(face));
        LoopClock clock(at(12, 59, 28), 300);
        // brighter digits and blended ones move, too
        clock.display.set_brightness(0.4f);
        clock.display.set_digit_effect(digit_effect);
        clock.display.set_effect_speed(GetParam());
        clock.display.set_face(face, clock.now);
        clock.display.set_display_effect(effect);
        clock.run(5000);
        if (face == Face::TIME) {
          clock.display.set_effect_speed(100);
          clock.run(2000);
          clock.run(1000, [&] {
            if (clock.into_second() == 460) {
              EXPECT_EQ(clock.picture.digits, clock.get_time());
            }
          });
        }
        if (HasFailure())
          return;
      }
    }
  }
}

TEST_P(NixieEffect, BringsValuesAndTheTimeAtAnyTime) {
  const uint32_t steps = 100;
  for (const Effect effect : {Effect::DECODE, Effect::RUBBER_BAND}) {
    const uint32_t duration = effect_duration(effect) * 100 / GetParam();
    for (uint32_t i = 0; i < steps; i++) {
      SCOPED_TRACE(::testing::Message() << int(effect) << " " << i);
      LoopClock clock(at(12, 34, 5), i * 10);
      clock.display.set_display_effect(effect);
      clock.display.set_effect_speed(GetParam());
      if (i % 2 == 0) {
        clock.display.show_text("42", 100 + duration, clock.now);
        clock.run(duration + 10);
        EXPECT_EQ(clock.picture.digits, number_digits(42, 2));
        clock.run(100);
      } else {
        clock.display.set_face(Face::UNIX, clock.now);
        clock.run(500);
        clock.display.set_face(Face::TIME, clock.now);
        clock.run(20);
      }
      EXPECT_TRUE(clock.display.is_animating());
      // Its target is fixed, like with the other effects: at the end it can be an old second. The next picture is right.
      clock.run(duration + 20);
      EXPECT_FALSE(clock.display.is_animating());
      EXPECT_EQ(clock.picture.digits, clock.get_time());
      if (HasFailure())
        return;
    }
  }
}

/// The wake and sleep animations. The parameter is the speed in percent.
class SwitchOption : public ::testing::TestWithParam<int> {
 protected:
  void SetUp() override { this->speed_.set_percent(GetParam()); }
  uint32_t real_duration_(SwitchAnimation animation) const { return this->speed_.to_real(switch_duration(animation)); }
  Speed speed_;
};
INSTANTIATE_TEST_SUITE_P(Speeds, SwitchOption, ::testing::Values(25, 50, 75, 100, 200), speed_name);
constexpr SwitchAnimation NEW_ANIMATIONS[] = {SwitchAnimation::DECODE, SwitchAnimation::CATHODE_ORDER, SwitchAnimation::GLINTS,
                                              SwitchAnimation::FLIP_STAGGERED};

static LoopClock switching_clock(SwitchAnimation animation, uint32_t start, uint32_t speed) {
  LoopClock clock(at(12, 59, 58), start);
  clock.display.set_wake_animation(animation);
  clock.display.set_sleep_animation(animation);
  clock.display.set_wake_digit_fade(start % 20 == 0);
  clock.display.set_sleep_digit_fade(start % 30 == 0);
  clock.display.set_switch_speed(speed);
  set_format(clock, FORMATS[start / 10 % 5]);
  return clock;
}

TEST_P(SwitchOption, EndsWithTheTimeAndSleepsBackwards) {
  for (const SwitchAnimation animation : NEW_ANIMATIONS) {
    const uint32_t duration = this->real_duration_(animation);
    for (uint32_t start = 0; start < 1000; start += 30) {
      SCOPED_TRACE(::testing::Message() << int(animation) << " " << start);
      LoopClock clock = switching_clock(animation, start, GetParam());
      clock.run(20);
      for (const bool awake : {false, true}) {
        const uint32_t switched = clock.now;
        clock.display.set_awake(awake, switched);
        clock.display.set_brightness(awake ? 1.0f : 0.0f);
        clock.run(duration, [&] {
          const uint32_t elapsed = speed_.to_normal(clock.now - switched);
          const uint32_t position = awake ? elapsed : switch_duration(animation) - elapsed;
          if (clock.now - switched < duration) {
            EXPECT_EQ(clock.picture.digits, switch_frame(animation, clock.get_time(), position, scramble(switched))) << elapsed;
          }
        });
        EXPECT_FALSE(clock.display.is_animating());
        EXPECT_EQ(clock.display.is_lit(clock.now), awake);
        clock.run(300);
      }
      EXPECT_EQ(clock.picture.digits, clock.get_time());
      if (HasFailure())
        return;
    }
  }
}

TEST_P(SwitchOption, WorksWithEveryDigitEffect) {
  for (const SwitchAnimation animation : NEW_ANIMATIONS) {
    for (const Effect effect : DIGIT_EFFECTS) {
      for (uint32_t start = 0; start < 1000; start += 170) {
        SCOPED_TRACE(::testing::Message() << int(animation) << " " << int(effect) << " " << start);
        LoopClock clock = switching_clock(animation, start, GetParam());
        clock.display.set_digit_effect(effect);
        clock.display.set_display_effect(Effect::DECODE);
        clock.display.set_awake(false, clock.now);
        clock.run(this->real_duration_(animation) + 20);
        EXPECT_FALSE(clock.display.is_lit(clock.now));
        clock.display.set_awake(true, clock.now);
        const uint32_t switched = clock.now;
        clock.run(this->real_duration_(animation) - 10, [&] {
          // one step after the other towards the front, whatever the digit effect does
          if (animation == SwitchAnimation::CATHODE_ORDER) {
            const uint32_t elapsed = speed_.to_normal(clock.now - switched);
            // an effect that ran before was already on its way to the next second
            EXPECT_TRUE(clock.picture.digits == switch_frame(animation, clock.get_time(), elapsed) ||
                        clock.picture.digits == switch_frame(animation, clock.get_next_time(), elapsed));
          }
        });
        // the first effect after it can be late, and glows or flips in the first half of the second
        clock.run(2000);
        clock.run(1000, [&] {
          if (clock.into_second() == 460) {
            EXPECT_EQ(clock.picture.digits, clock.get_time());
          }
        });
        if (HasFailure())
          return;
      }
    }
  }
}

TEST_P(SwitchOption, TurnsAroundInTheMiddle) {
  for (const SwitchAnimation animation : NEW_ANIMATIONS) {
    const uint32_t duration = this->real_duration_(animation);
    for (uint32_t turn = 10; turn < duration; turn += duration / 20) {
      for (const bool awake : {false, true}) {
        SCOPED_TRACE(::testing::Message() << int(animation) << " " << turn << " " << awake);
        LoopClock clock = switching_clock(animation, 0, GetParam());
        clock.run(100);
        if (awake) {
          clock.display.set_awake(false, clock.now);
          clock.run(duration + 100);
        }
        clock.display.set_awake(awake, clock.now);
        clock.run(turn);
        const Digits before = clock.picture.digits;
        clock.display.set_awake(!awake, clock.now);
        // other speeds round the position
        if (GetParam() == 100) {
          EXPECT_EQ(clock.display.get_picture(clock.now).digits, before);
        }
        clock.run(duration + 20);
        EXPECT_FALSE(clock.display.is_animating());
        EXPECT_EQ(clock.display.is_lit(clock.now), !awake);
        if (!awake) {
          EXPECT_EQ(clock.picture.digits, clock.get_time());
        }
        if (HasFailure())
          return;
      }
    }
  }
}

TEST(Pendulum, SwingsWithoutAGapOrAJump) {
  LoopClock clock(at(23, 59, 50), 0);
  clock.display.set_dots_mode(DotsMode::PENDULUM);
  clock.display.set_dots_fade_in(true);
  clock.display.set_dots_fade_out(true);
  clock.run(1500);
  std::array<float, 2> last = clock.dots;
  clock.run(20000, [&] {
    // the light looks the same in total: the levels are squared
    EXPECT_NEAR(std::sqrt(clock.dots[0]) + std::sqrt(clock.dots[1]), 1.0f, 0.001f);
    for (int dot = 0; dot < 2; dot++)
      EXPECT_LE(std::abs(std::sqrt(clock.dots[dot]) - std::sqrt(last[dot])), 0.101f) << clock.into_second();
    last = clock.dots;
    if (clock.into_second() == 500) {
      const int lit = clock.get_time()[5] % 2;
      EXPECT_EQ(clock.dots[lit], 1.0f);
      EXPECT_EQ(clock.dots[1 - lit], 0.0f);
    }
  });
}

TEST(Pendulum, WaitsForALateSecond) {
  LoopClock clock(12 * 3600, 0);
  clock.display.set_dots_mode(DotsMode::PENDULUM);
  clock.display.set_dots_fade_in(true);
  clock.display.set_dots_fade_out(true);
  clock.display.set_dots_duration(1000);
  clock.run(980);
  const std::array dots{clock.display.get_dot_level(0, clock.now + 50), clock.display.get_dot_level(1, clock.now + 50)};
  EXPECT_NEAR(dots[0] + dots[1], 1.0f, 0.02f);
  for (uint32_t late = 50; late < 1000; late += 50) {
    EXPECT_EQ(clock.display.get_dot_level(0, clock.now + late), dots[0]);
    EXPECT_EQ(clock.display.get_dot_level(1, clock.now + late), dots[1]);
  }
}

TEST(Pendulum, TheDurationLimitsEachSwing) {
  for (const uint32_t duration : {50, 100, 200, 500, 800, 900, 1000}) {
    LoopClock clock(at(12, 0, 0), 0);
    clock.display.set_dots_mode(DotsMode::PENDULUM);
    clock.display.set_dots_duration(duration);
    clock.run(4000);
    uint32_t lit = 0;
    clock.run(4000, [&] { lit += (std::sqrt(clock.dots[0]) >= 0.499f) * 10; });
    // at least half as bright, twice in the 4 s
    EXPECT_NEAR(lit, 2 * duration, 40) << duration;
  }
}

TEST(Pendulum, FadesInAndOutOnlyIfWanted) {
  for (const bool in : {false, true}) {
    for (const bool out : {false, true}) {
      LoopClock clock(at(12, 0, 0), 0);
      ClockDisplay &display = clock.display;
      display.set_dots_mode(DotsMode::PENDULUM);
      display.set_dots_fade_in(in);
      display.set_dots_fade_out(out);
      display.set_dots_fade_length(200);
      for (const uint8_t second : {10, 11}) {
        const uint8_t lit = second % 2;
        const uint32_t start = second * 1000;
        display.set_time(12, 0, second, start);
        // the swing is over when the second changes
        for (const uint32_t t : {0, 100, 800}) {
          EXPECT_FLOAT_EQ(display.get_dot_level(lit, start + t), 1.0f);
          EXPECT_FLOAT_EQ(display.get_dot_level(1 - lit, start + t), 0.0f);
        }
        EXPECT_FLOAT_EQ(std::sqrt(display.get_dot_level(lit, start + 900)), out ? 0.5f : 1.0f);
        EXPECT_FLOAT_EQ(std::sqrt(display.get_dot_level(1 - lit, start + 900)), in ? 0.5f : 0.0f);
        // it waits when the next second comes late
        EXPECT_NEAR(std::sqrt(display.get_dot_level(lit, start + 1050)), out ? 0.0f : 1.0f, 0.006f);
        EXPECT_NEAR(std::sqrt(display.get_dot_level(1 - lit, start + 1050)), in ? 1.0f : 0.0f, 0.006f);
      }
    }
  }
}

TEST(Pendulum, SwingsAsLongAsTheFade) {
  LoopClock clock(at(12, 0, 0), 0);
  clock.display.set_dots_mode(DotsMode::PENDULUM);
  clock.display.set_dots_fade_in(true);
  clock.display.set_dots_fade_out(true);
  clock.display.set_dots_fade_length(1000);
  clock.run(2500);
  // always on the way from one dot to the other
  EXPECT_NEAR(std::sqrt(clock.dots[0]), 0.5f, 0.02f);
  EXPECT_NEAR(std::sqrt(clock.dots[1]), 0.5f, 0.02f);
}

/// How bright the dots look `elapsed` ms after the start of an even second
float dots_light(ClockDisplay &display, uint32_t elapsed) {
  display.set_time(12, 0, 10, 10000);
  if (elapsed >= 1000)
    display.set_time(12, 0, 11, 11000);
  EXPECT_EQ(display.get_dot_level(0, 10000 + elapsed), display.get_dot_level(1, 10000 + elapsed));
  return std::sqrt(display.get_dot_level(0, 10000 + elapsed));
}

ClockDisplay blinking(DotsMode mode, uint32_t duration, bool fade_in, bool fade_out, uint32_t fade) {
  LoopClock clock(at(12, 0, 0), 0);
  clock.display.set_dots_mode(mode);
  clock.display.set_dots_duration(duration);
  clock.display.set_dots_fade_in(fade_in);
  clock.display.set_dots_fade_out(fade_out);
  // without a digit effect, 100 % are 100 ms
  clock.display.set_dots_fade_length(fade);
  // LoopClock runs just before the wrap-around, the times of dots_light() are after it
  return clock.display;
}

TEST(DotsFade, InAndOutAreIndependent) {
  for (const bool in : {false, true}) {
    for (const bool out : {false, true}) {
      ClockDisplay display = blinking(DotsMode::EVERY_SECOND, 500, in, out, 200);
      EXPECT_FLOAT_EQ(dots_light(display, 0), 1.0f);
      EXPECT_FLOAT_EQ(dots_light(display, 300), 1.0f);
      EXPECT_FLOAT_EQ(dots_light(display, 400), out ? 0.5f : 1.0f);
      EXPECT_FLOAT_EQ(dots_light(display, 500), 0.0f);
      EXPECT_FLOAT_EQ(dots_light(display, 800), 0.0f);
      EXPECT_FLOAT_EQ(dots_light(display, 900), in ? 0.5f : 0.0f);
      EXPECT_FLOAT_EQ(dots_light(display, 1000), 1.0f);
    }
  }
}

TEST(DotsFade, ComesInTogetherWithTheNewDigit) {
  for (const uint8_t speed : {70, 100, 200}) {
    LoopClock clock(at(12, 0, 0), 0);
    clock.display.set_digit_effect(Effect::FADE);
    clock.display.set_effect_speed(speed);
    clock.display.set_dots_fade_in(true);
    clock.run(2000);
    int compared = 0;
    clock.run(8000, [&] {
      const uint8_t shown = clock.picture.digits[5];
      // the even seconds bring the dots
      if (clock.get_time()[5] % 2 == 0)
        return;
      if (shown == clock.get_time()[5]) {
        // the next digit isn't there yet: up to one step of the loop
        EXPECT_NEAR(clock.dots[0], 0.0f, 0.01f) << clock.into_second();
      } else {
        EXPECT_NEAR(std::sqrt(clock.dots[0]), std::sqrt(clock.picture.lit_us[5] / 1000.0f), 0.2f) << clock.into_second();
        compared++;
      }
    });
    EXPECT_NEAR(compared, 4 * 20 * 100 / speed, 8);
  }
}

TEST(DotsFade, IsAsLongAsTheNewDigitComesIn) {
  struct Case {
    Effect effect;
    uint32_t duration, slow;  // at 100 and 50 % effect speed
  };
  for (const Case &c : {Case{Effect::NONE, 100, 100}, Case{Effect::GLOW, 100, 100}, Case{Effect::FLIP_SEQUENCE, 100, 200},
                        Case{Effect::FLIP_ALL, 500, 1000}, Case{Effect::FADE, 200, 400}, Case{Effect::CROSSFADE, 200, 400},
                        Case{Effect::CATHODE_ORDER, 150, 300}, Case{Effect::ODOMETER, 200, 400}, Case{Effect::FLIP_STAGGERED, 200, 400}}) {
    for (const bool slow : {false, true}) {
      for (const uint32_t percent : {50, 100}) {
        SCOPED_TRACE(testing::Message() << static_cast<int>(c.effect) << " " << slow << " " << percent);
        ClockDisplay display = blinking(DotsMode::EVERY_2_SECONDS, 1000, true, true, percent);
        display.set_digit_effect(c.effect);
        display.set_effect_speed(slow ? 50 : 100);
        const uint32_t duration = (slow ? c.slow : c.duration) * percent / 100;
        EXPECT_FLOAT_EQ(dots_light(display, 1000 - duration), 1.0f);
        EXPECT_NEAR(dots_light(display, 1000 - duration / 2), 0.5f, 0.02f);
        EXPECT_FLOAT_EQ(dots_light(display, 1000), 0.0f);
      }
    }
  }
}

/// A temperature comes with 12:00:30 instead of the time. Its dots are dark, those of the time would be on.
TEST(DotsFade, DoesNotStartTowardsAValue) {
  for (const bool value : {false, true}) {
    for (const DotsMode mode : {DotsMode::EVERY_2_SECONDS, DotsMode::PENDULUM}) {
      ClockDisplay display = blinking(mode, 1000, true, true, 400);
      display.set_display_interval(1);
      display.set_extra_face(Face::TEMPERATURE, true);
      if (value)
        display.set_temperature(21.0f);
      display.set_time(12, 0, 29, 29000);
      EXPECT_FLOAT_EQ(std::sqrt(display.get_dot_level(0, 29800)), value ? 0.0f : 0.5f);
      const float lit = mode == DotsMode::PENDULUM ? 1.0f : 0.0f;
      EXPECT_FLOAT_EQ(std::sqrt(display.get_dot_level(1, 29800)), value ? lit : 0.5f);
      display.set_time(12, 0, 30, 30000);
      EXPECT_FLOAT_EQ(display.get_dot_level(0, 30000), value ? 0.0f : 1.0f);
    }
  }
  // a fade in the middle of that second is not affected
  ClockDisplay display = blinking(DotsMode::EVERY_SECOND, 500, true, true, 200);
  display.set_display_interval(1);
  display.set_extra_face(Face::TEMPERATURE, true);
  display.set_temperature(21.0f);
  display.set_time(12, 0, 29, 29000);
  EXPECT_FLOAT_EQ(std::sqrt(display.get_dot_level(0, 29400)), 0.5f);
  EXPECT_FLOAT_EQ(display.get_dot_level(0, 29900), 0.0f);
}

/// Every 5 minutes at second 0: what comes next depends on the next minute
TEST(DotsFade, KnowsAValueThatComesWithTheNextMinute) {
  for (const uint8_t minute : {4, 5, 59}) {
    ClockDisplay display = blinking(DotsMode::EVERY_2_SECONDS, 1000, true, true, 400);
    display.set_display_interval(3);
    display.set_display_second(0);
    display.set_extra_face(Face::TEMPERATURE, true);
    display.set_temperature(21.0f);
    display.set_time(12, minute, 59, 59000);
    EXPECT_FLOAT_EQ(std::sqrt(display.get_dot_level(0, 59800)), minute == 5 ? 0.5f : 0.0f) << int(minute);
    display.set_time(minute == 59 ? 13 : 12, (minute + 1) % 60, 0, 60000);
    EXPECT_EQ(display.get_picture(60000).digits[2] == 2, minute != 5) << int(minute);
  }
}

TEST(DotsFade, StartsInTheSecondBefore) {
  ClockDisplay display = blinking(DotsMode::EVERY_2_SECONDS, 1000, true, true, 400);
  EXPECT_FLOAT_EQ(dots_light(display, 0), 1.0f);
  EXPECT_FLOAT_EQ(dots_light(display, 600), 1.0f);
  EXPECT_FLOAT_EQ(dots_light(display, 800), 0.5f);
  EXPECT_FLOAT_EQ(dots_light(display, 1000), 0.0f);
  EXPECT_FLOAT_EQ(dots_light(display, 1600), 0.0f);
  EXPECT_FLOAT_EQ(dots_light(display, 1800), 0.5f);
}

TEST(DotsFade, IsNeverLongerThanTheDotsAreLitOrDark) {
  ClockDisplay display = blinking(DotsMode::EVERY_SECOND, 200, true, true, 1000);
  EXPECT_FLOAT_EQ(dots_light(display, 100), 0.5f);
  EXPECT_FLOAT_EQ(dots_light(display, 800), 0.0f);
  EXPECT_FLOAT_EQ(dots_light(display, 900), 0.5f);
  EXPECT_NEAR(dots_light(display, 999), 1.0f, 0.006f);
  // no fade while they are always on
  display = blinking(DotsMode::EVERY_SECOND, 1000, true, true, 200);
  EXPECT_FLOAT_EQ(dots_light(display, 0), 1.0f);
  display = blinking(DotsMode::STEADY, 300, true, true, 200);
  EXPECT_FLOAT_EQ(dots_light(display, 0), 1.0f);
  EXPECT_FLOAT_EQ(dots_light(display, 400), 1.0f);
}

TEST(DotsFade, BothAreEquallyLong) {
  // lit for 300 ms of 2 s, or for 800 ms of 1 s: the shorter time counts for both
  for (const DotsMode mode : {DotsMode::EVERY_2_SECONDS, DotsMode::PENDULUM}) {
    ClockDisplay display = blinking(mode, 300, true, true, 600);
    display.set_time(12, 0, 10, 10000);
    EXPECT_FLOAT_EQ(std::sqrt(display.get_dot_level(0, 10150)), 0.5f);
    display.set_time(12, 0, 11, 11000);
    EXPECT_FLOAT_EQ(display.get_dot_level(0, 11700), 0.0f);
    EXPECT_FLOAT_EQ(std::sqrt(display.get_dot_level(0, 11850)), 0.5f);
  }
  ClockDisplay display = blinking(DotsMode::EVERY_SECOND, 800, true, true, 600);
  EXPECT_FLOAT_EQ(dots_light(display, 600), 1.0f);
  EXPECT_FLOAT_EQ(dots_light(display, 700), 0.5f);
  EXPECT_FLOAT_EQ(dots_light(display, 900), 0.5f);
  // a single one has all the time
  display = blinking(DotsMode::EVERY_2_SECONDS, 300, true, false, 600);
  EXPECT_FLOAT_EQ(dots_light(display, 1700), 0.5f);
  display = blinking(DotsMode::EVERY_SECOND, 800, false, true, 600);
  EXPECT_FLOAT_EQ(dots_light(display, 500), 0.5f);
}

TEST(DotsFade, FallingAsleepHoldsTheLightOfTheMoment) {
  ClockDisplay display = blinking(DotsMode::EVERY_SECOND, 500, false, true, 200);
  display.set_sleep_animation(SwitchAnimation::SLIDE);
  display.set_sleep_fade(false);
  display.set_sleep_digit_fade(false);
  EXPECT_FLOAT_EQ(dots_light(display, 400), 0.5f);
  display.set_awake(false, 10400);
  EXPECT_FLOAT_EQ(std::sqrt(display.get_dot_level(0, 10401)), 0.5f);
}

constexpr Face FACES[] = {Face::COUNTDOWN, Face::PERCENT, Face::SECONDS_LEFT, Face::UNIX, Face::BINARY, Face::COUNT_UP, Face::NUMBER, Face::DATE, Face::HUMIDITY};

/// Shows a face in an even second that starts at 10000, with a countdown and a count up of a few hours
ClockDisplay with_face(Face face) {
  LoopClock clock(at(12, 0, 0), 0);
  clock.display.set_face(face, clock.now);
  clock.display.set_countdown_target(1798010000);
  clock.display.set_count_up_start(1797990000);
  clock.display.set_number_dot(1, true);
  clock.display.set_date(24, 12, 2026);
  clock.display.set_humidity(34);
  clock.display.set_time(12, 0, 10, 10000, 1798000000);
  return clock.display;
}

TEST(FaceDots, EachFaceHasItsOwnOnesByDefault) {
  for (const Face face : FACES) {
    ClockDisplay display = with_face(face);
    const auto before = std::array{display.get_dot_level(0, 10500), display.get_dot_level(1, 10500)};
    // the mode of the time doesn't matter
    display.set_dots_mode(DotsMode::OFF);
    EXPECT_EQ(before, (std::array{display.get_dot_level(0, 10500), display.get_dot_level(1, 10500)}));
    // and back
    display.set_face_dots_mode(DotsMode::OFF);
    display.set_face_dots_mode({});
    EXPECT_EQ(before, (std::array{display.get_dot_level(0, 10500), display.get_dot_level(1, 10500)}));
  }
}

TEST(FaceDots, EveryFaceTakesEveryMode) {
  for (const Face face : FACES) {
    for (int i = 0; i < DOTS_MODE_COUNT; i++) {
      SCOPED_TRACE(testing::Message() << static_cast<int>(face) << " " << i);
      const auto mode = static_cast<DotsMode>(i);
      ClockDisplay display = with_face(face), time = with_face(Face::TIME);
      display.set_face_dots_mode(mode);
      // on the faces "hh:mm" changes nothing
      display.set_show_seconds(false);
      display.set_dots_mode(DotsMode::OFF);
      time.set_dots_mode(mode);
      for (uint32_t second = 10; second < 12; second++) {
        for (ClockDisplay *each : {&display, &time}) {
          each->set_time(12, 0, second, second * 1000, 1798000000 + second - 10);
          each->set_dots_duration(500);
        }
        for (uint32_t t = 0; t < 1000; t += 50) {
          for (uint8_t dot = 0; dot < DOT_COUNT; dot++)
            EXPECT_EQ(display.get_dot_level(dot, second * 1000 + t), time.get_dot_level(dot, second * 1000 + t)) << t;
        }
      }
    }
  }
}

TEST(FaceDots, AreHeldInTheAnimations) {
  ClockDisplay display = with_face(Face::PERCENT);
  display.set_face_dots_mode(DotsMode::BLIP);
  display.set_dots_mode(DotsMode::STEADY);
  display.set_sleep_animation(SwitchAnimation::SLIDE);
  display.set_sleep_fade(false);
  // between two blips they stay dark, although the dots of the time are on
  display.set_awake(false, 10500);
  EXPECT_EQ(display.get_dot_level(0, 10510), 0.0f);
}

TEST(FaceDots, TheZerosOfTheCountdownBlinkWithTheirDots) {
  ClockDisplay display = with_face(Face::COUNTDOWN);
  display.set_face_dots_mode(DotsMode::OFF);
  display.set_countdown_target(1798000000);
  EXPECT_EQ(display.get_dot_level(0, 10100), 1.0f);
  EXPECT_EQ(display.get_dot_level(0, 10600), 0.0f);
}

TEST(Blip, IsBrightAtOnceAndFadesOutIfWanted) {
  for (const bool out : {false, true}) {
    // neither the fade in nor the duration counts
    ClockDisplay display = blinking(DotsMode::BLIP, 1000, true, out, 200);
    for (const uint32_t second : {0, 1000}) {
      EXPECT_FLOAT_EQ(dots_light(display, second), 1.0f);
      EXPECT_FLOAT_EQ(dots_light(display, second + 99), 1.0f);
      EXPECT_FLOAT_EQ(dots_light(display, second + 200), out ? 0.5f : 0.0f);
      EXPECT_FLOAT_EQ(dots_light(display, second + 300), 0.0f);
      EXPECT_FLOAT_EQ(dots_light(display, second + 999), 0.0f);
    }
  }
}

TEST(Pendulum, TheRightDotStaysDarkWithoutSeconds) {
  LoopClock clock(at(12, 0, 0), 0);
  clock.display.set_dots_mode(DotsMode::PENDULUM);
  clock.display.set_dots_fade_in(true);
  clock.display.set_dots_fade_out(true);
  clock.display.set_show_seconds(false);
  float brightest = 0.0f;
  clock.run(3000, [&] {
    EXPECT_EQ(clock.dots[1], 0.0f);
    brightest = std::max(brightest, clock.dots[0]);
  });
  EXPECT_EQ(brightest, 1.0f);
}

TEST(Pendulum, GoesOnInTheAnimationsAndStopsForOtherPictures) {
  LoopClock clock(at(12, 0, 0), 500), steady(at(12, 0, 0), 500);
  for (LoopClock *each : {&clock, &steady}) {
    each->display.set_dots_mode(DotsMode::PENDULUM);
    each->display.set_dots_fade_in(true);
    each->display.set_dots_fade_out(true);
    each->display.set_wake_animation(SwitchAnimation::ONE_BY_ONE);
    each->display.set_sleep_animation(SwitchAnimation::NONE);
    each->display.set_sleep_fade(false);
    each->run(2000);
  }
  clock.display.set_awake(false, clock.now);
  clock.run(1000);
  steady.run(1000);
  EXPECT_EQ(clock.dots, (std::array<float, 2>{}));
  clock.display.set_awake(true, clock.now);
  for (uint32_t t = 10; t < 3000; t += 10) {
    clock.run(10);
    steady.run(10);
    EXPECT_EQ(clock.dots[0], t < 300 ? 0.0f : steady.dots[0]) << t;
    EXPECT_EQ(clock.dots[1], t < 750 ? 0.0f : steady.dots[1]) << t;
  }
  // a text without dots, the timer with its own ones, no time
  clock.display.show_text("424242", 0, clock.now);
  clock.run(1000, [&] { EXPECT_EQ(clock.dots, (std::array<float, 2>{})); });
  clock.display.start_timer(10, clock.now);
  clock.run(3000, [&] { EXPECT_EQ(clock.dots[0], clock.dots[1]); });
  clock.display.stop_timer(clock.now);
  clock.display.clear(clock.now);
  EXPECT_EQ(clock.display.get_dot_level(0, clock.now) + clock.display.get_dot_level(1, clock.now), 0.0f);
}
