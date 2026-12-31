#include <functional>

#include <gtest/gtest.h>

#include "loop_clock.h"

// When something else comes with an effect of the whole display, both of them go on: each tube and dot until the effect gets there, and
// from the moment on when it has passed.
using namespace esphome::nixie_tubes;

static constexpr uint32_t at(uint32_t hour, uint32_t minute, uint32_t second) { return hour * 3600 + minute * 60 + second; }
constexpr Effect NIXIE_EFFECTS[] = {Effect::SHIFT_LEFT, Effect::SHIFT_RIGHT, Effect::FLIP_ALL,    Effect::FLIP_SEQUENCE, Effect::FADE,
                                    Effect::CROSSFADE,  Effect::DECODE,      Effect::RUBBER_BAND, Effect::FLIP_STAGGERED};

struct Change {
  const char *name;
  std::function<void(LoopClock &)> before, change;
};
static const std::vector<Change> CHANGES = {
    {"time to face", [](LoopClock &) {}, [](LoopClock &clock) { clock.display.set_face(Face::UNIX, clock.now); }},
    {"face to time", [](LoopClock &clock) { clock.display.set_face(Face::UNIX, clock.now); },
     [](LoopClock &clock) { clock.display.set_face(Face::TIME, clock.now); }},
    {"fast face to time", [](LoopClock &clock) { clock.display.set_face(Face::PERCENT, clock.now); },
     [](LoopClock &clock) { clock.display.set_face(Face::TIME, clock.now); }},
    {"time to timer", [](LoopClock &) {}, [](LoopClock &clock) { clock.display.start_timer(100, clock.now); }},
    {"timer to time", [](LoopClock &clock) { clock.display.start_timer(100, clock.now); },
     [](LoopClock &clock) { clock.display.stop_timer(clock.now); }},
    {"timer to another one", [](LoopClock &clock) { clock.display.start_timer(100, clock.now); },
     [](LoopClock &clock) { clock.display.start_timer(5000, clock.now); }},
    {"blinking zeros to time",
     [](LoopClock &clock) {
       clock.display.start_timer(1, clock.now);
       clock.run(1000);
     },
     [](LoopClock &clock) { clock.display.stop_timer(clock.now); }},
    {"text to time", [](LoopClock &clock) { clock.display.show_text("12.34.56", 0, clock.now); },
     [](LoopClock &clock) { clock.display.show_text("", 0, clock.now); }},
    {"time to text", [](LoopClock &) {}, [](LoopClock &clock) { clock.display.show_text("65.43", 0, clock.now); }},
    {"timer to a face on cue", [](LoopClock &clock) { clock.display.start_timer(100, clock.now); },
     [](LoopClock &clock) { clock.display.show_values("unix_time", 10000, clock.now); }},
};

/// The parameter is the speed in percent
class Transition : public ::testing::TestWithParam<int> {};
INSTANTIATE_TEST_SUITE_P(Speeds, Transition, ::testing::Values(50, 100), [](const auto &info) { return std::to_string(info.param); });

TEST_P(Transition, BothPicturesGoOnUntilTheEndOfTheEffect) {
  Speed speed;
  speed.set_percent(GetParam());
  for (const Change &change : CHANGES) {
    for (const Effect effect : NIXIE_EFFECTS) {
      for (const uint32_t into_second : {200, 750}) {
        SCOPED_TRACE(::testing::Message() << change.name << ", effect " << int(effect) << ", " << into_second);
        // one with the effect, one that stays as it was, and one that changes at once
        LoopClock clock(at(12, 34, 17), into_second), old_clock(at(12, 34, 17), into_second), new_clock(at(12, 34, 17), into_second);
        for (LoopClock *each : {&clock, &old_clock, &new_clock}) {
          each->display.set_effect_speed(GetParam());
          change.before(*each);
          each->run(1000);
        }
        clock.display.set_display_effect(effect);
        change.change(clock);
        change.change(new_clock);
        const uint32_t start = clock.now;
        clock.run(3000, [&] {
          old_clock.run(10);
          new_clock.run(10);
          const uint32_t elapsed = speed.to_normal(clock.now - start);
          Digits frame;
          const bool over = transition_frame(effect, elapsed, scramble(start), frame);
          for (uint8_t i = 0; i < TUBE_COUNT; i++) {
            const uint8_t old_digit = old_clock.picture.digits[i], new_digit = new_clock.picture.digits[i];
            const bool both_dark = old_digit == BLANK && new_digit == BLANK;
            const uint8_t expected = over                                              ? new_digit
                                     : effect == Effect::DECODE && both_dark           ? BLANK
                                     : frame[i] >= FIRST_NEW_TUBE                      ? new_clock.picture.digits[frame[i] - FIRST_NEW_TUBE]
                                     : frame[i] >= FIRST_OLD_TUBE                      ? old_clock.picture.digits[frame[i] - FIRST_OLD_TUBE]
                                                                                       : frame[i];
            EXPECT_EQ(clock.picture.digits[i], expected) << "tube " << int(i) << " after " << elapsed;
            if (effect == Effect::CROSSFADE && !over && old_digit != new_digit) {
              EXPECT_EQ(clock.picture.old_digits[i], old_digit);
            }
          }
          for (uint8_t dot = 0; dot < DOT_COUNT; dot++) {
            const DotTransition light = transition_dot(effect, elapsed, scramble(start), dot);
            const float level =
                light.old_level * std::sqrt(old_clock.dots[light.dot]) + light.new_level * std::sqrt(new_clock.dots[light.dot]);
            EXPECT_NEAR(std::sqrt(clock.dots[dot]), level, 0.001f) << "dot " << int(dot) << " after " << elapsed;
          }
          EXPECT_EQ(clock.display.is_animating(), !over);
        });
        if (HasFailure())
          return;
      }
    }
  }
}

TEST_P(Transition, TheOldTubesKeepTheirDigitEffect) {
  for (const Effect digit_effect : {Effect::FLIP_ALL, Effect::FLIP_SEQUENCE, Effect::FADE, Effect::CROSSFADE, Effect::GLOW, Effect::ODOMETER}) {
    for (uint32_t into_second = 0; into_second < 1000; into_second += 90) {
      SCOPED_TRACE(::testing::Message() << int(digit_effect) << " " << into_second);
      LoopClock clock(at(12, 59, 57), into_second), old_clock(at(12, 59, 57), into_second);
      for (LoopClock *each : {&clock, &old_clock}) {
        each->display.set_brightness(0.4f);
        each->display.set_digit_effect(digit_effect);
        each->display.set_effect_speed(GetParam());
        each->run(2000);
      }
      clock.display.set_display_effect(Effect::FLIP_SEQUENCE);
      clock.display.show_text("424242", 0, clock.now);
      for (uint32_t t = 10; t < 500U * 100 / GetParam(); t += 10) {
        clock.run(10);
        old_clock.run(10);
        // the last tube is the last one that flips
        ASSERT_EQ(clock.picture.digits[5], old_clock.picture.digits[5]) << t;
        ASSERT_EQ(clock.picture.lit_us[5], old_clock.picture.lit_us[5]) << t;
        ASSERT_EQ(clock.picture.old_lit_us[5], old_clock.picture.old_lit_us[5]) << t;
      }
    }
  }
}

TEST(Transition, AFaceComesInTimeWithTheNextSecond) {
  for (const bool in_place : {true, false}) {
    LoopClock clock(at(12, 34, 28), 0);
    clock.display.set_digit_effect(Effect::FLIP_SEQUENCE);
    clock.display.set_dots_mode(DotsMode::EVERY_SECOND);
    clock.display.set_dots_duration(500);
    clock.display.set_dots_fade_in(true);
    clock.display.set_display_effect(in_place ? Effect::FLIP_SEQUENCE : Effect::SHIFT_LEFT);
    clock.display.set_humidity(50);
    clock.display.set_extra_face(Face::HUMIDITY, true);
    clock.run(1950);
    // the last digit already flips to the second in which the face comes
    EXPECT_TRUE(clock.display.is_animating());
    // and the dot gets bright, but only if it stays
    EXPECT_EQ(clock.dots[1] > 0.0f, in_place);
    clock.run(60);
    EXPECT_EQ(clock.picture.digits[in_place ? 5 : 4], 0);
    EXPECT_EQ(clock.dots[1], in_place ? 1.0f : 0.0f);
  }
}

TEST(Transition, TheNoiseGoesOn) {
  for (const bool to_noise : {true, false}) {
    LoopClock clock(at(12, 34, 5), 300);
    if (!to_noise) {
      clock.display.set_face(Face::NOISE, clock.now);
      clock.run(1000);
    }
    clock.display.set_effect_speed(10);
    clock.display.set_display_effect(Effect::FLIP_SEQUENCE);
    clock.display.set_face(to_noise ? Face::NOISE : Face::TIME, clock.now);
    if (to_noise)
      clock.run(1010);
    // the first tube is the new one then, and the last one still the old one
    const uint8_t tube = to_noise ? 0 : 5;
    int changes = 0;
    for (int i = 0; i < 480; i++) {
      const uint8_t before = clock.picture.digits[tube];
      clock.run(10);
      changes += clock.picture.digits[tube] != before;
    }
    EXPECT_GE(changes, 2) << to_noise;
  }
}

TEST(Transition, ANewOneReplacesTheRunningOne) {
  LoopClock clock(at(12, 34, 5), 300);
  clock.display.set_display_effect(Effect::FLIP_SEQUENCE);
  clock.display.show_text("111111", 0, clock.now);
  clock.run(200);
  EXPECT_EQ(clock.picture.digits, (Digits{1, 1, 0, 4, 0, 5}));
  clock.display.show_text("", 0, clock.now);
  clock.run(150);
  EXPECT_EQ(clock.picture.digits, (Digits{1, 5, 1, 1, 1, 1}));
  // something without an effect ends it
  clock.display.set_display_effect(Effect::NONE);
  clock.display.start_timer(60, clock.now);
  clock.run(10);
  EXPECT_EQ(clock.picture.digits, (Digits{0, 0, 0, 1, 0, 0}));
  EXPECT_FALSE(clock.display.is_animating());
}

TEST(Transition, ATextCanChangeMeanwhile) {
  LoopClock clock(at(12, 34, 5), 0);
  clock.display.set_display_effect(Effect::FLIP_SEQUENCE);
  clock.display.show_text("111111", 0, clock.now);
  clock.run(250);
  clock.display.show_text("222222", 0, clock.now);
  clock.run(10);
  EXPECT_EQ(clock.picture.digits, (Digits{2, 2, 6, 4, 0, 5}));
}
