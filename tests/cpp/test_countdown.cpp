#include <gtest/gtest.h>

#include "loop_clock.h"

// The end of the countdown as the main clock face, e.g. at New Year: hundredths, no digit effect on them, and nothing that covers it
using namespace esphome::nixie_tubes;

/// Not midnight: the Unix time of LoopClock starts again there
constexpr uint32_t END = 12 * 3600;
/// `left` is how many seconds are left.
static LoopClock countdown_clock(uint32_t left, uint32_t hundredths = 60, uint32_t count_up = 600) {
  LoopClock clock(END - left);
  clock.display.set_countdown_target(1798000000 + END);
  clock.display.set_countdown_hundredths(hundredths);
  clock.display.set_countdown_count_up(count_up);
  clock.display.set_face(Face::COUNTDOWN, clock.now);
  clock.run(20);
  return clock;
}
/// Of the first four tubes
static int get_seconds(const Digits &digits) { return (digits[0] * 10 + digits[1]) * 60 + digits[2] * 10 + digits[3]; }

TEST(CountdownEnd, OnlyTheMinutesAndSecondsHaveTheDigitEffect) {
  for (const Effect effect : {Effect::FLIP_SEQUENCE, Effect::FADE, Effect::CROSSFADE, Effect::GLOW, Effect::ODOMETER}) {
    SCOPED_TRACE(static_cast<int>(effect));
    LoopClock clock = countdown_clock(30);
    clock.display.set_brightness(0.4f);
    clock.display.set_digit_effect(effect);
    clock.run(1000);
    const uint16_t lit_us = clock.picture.lit_us[0];
    bool effect_seen = false;
    clock.run(5000, [&] {
      const uint32_t left = 9999 - (clock.into_second() / 20 * 20) % 10000;
      // with the resolution of the interval and the loop
      const uint32_t hundredths = clock.picture.digits[4] * 10 + clock.picture.digits[5], expected = left / 10 % 100;
      EXPECT_LE((hundredths + 100 - expected + 3) % 100, 6U) << hundredths << " " << expected;
      for (const uint8_t tube : {4, 5}) {
        EXPECT_EQ(clock.picture.lit_us[tube], lit_us);
        EXPECT_EQ(clock.picture.old_lit_us[tube], 0);
      }
      effect_seen = effect_seen || clock.picture.lit_us[3] != lit_us;
      EXPECT_TRUE(clock.display.is_animating());
    });
    EXPECT_TRUE(effect_seen);
  }
}

TEST(CountdownEnd, GoesThroughZeroWithoutAGap) {
  LoopClock clock = countdown_clock(62);
  clock.display.set_digit_effect(Effect::FLIP_SEQUENCE);
  clock.run(900);
  // still hours, minutes and seconds
  EXPECT_EQ(clock.picture.digits[3], 1);
  clock.run(58500);
  // in the middle of each second no effect is running
  for (int left = 3; left > -3; left--) {
    const int seconds = left > 0 ? left - 1 : -left;
    EXPECT_EQ(get_seconds(clock.picture.digits), seconds) << left;
    for (const float dot : clock.dots)
      EXPECT_EQ(dot, 1.0f);
    clock.run(1000);
  }
  clock.run(57000);
  EXPECT_EQ(clock.picture.digits, (Digits{0, 0, 0, 1, 0, 0}));
  EXPECT_FALSE(clock.display.is_animating());
  clock.run(540000);
  EXPECT_EQ(clock.picture.digits, clock.get_time());
}

TEST(CountdownEnd, NothingCoversTheLastAndTheFirstMinute) {
  LoopClock clock = countdown_clock(200);
  clock.display.set_status_display(true);
  clock.display.set_display_effect(Effect::DECODE);
  clock.display.set_display_interval(0);  // twice a minute
  clock.display.set_display_second(20);
  clock.display.set_humidity(50);
  clock.display.set_extra_face(Face::HUMIDITY, true);
  // these fades look at what comes next
  clock.display.set_face_dots_mode(DotsMode::EVERY_SECOND);
  clock.display.set_dots_duration(500);
  clock.display.set_dots_fade_in(true);
  clock.display.set_dots_fade_out(true);
  clock.run(1000);
  int covered = 0;
  const auto check = [&](bool finale) {
    covered = 0;
    clock.run(10000, [&] {
      // The tubes 1 and 2 show the minutes. The humidity leaves them dark, and "Decode" shows other digits.
      covered += clock.picture.digits[0] != 0 || clock.picture.digits[1] > 3;
      if (finale) {
        EXPECT_TRUE(clock.display.is_busy());
        EXPECT_EQ(covered, 0);
      }
    });
  };
  int before = 0;
  for (int i = 0; i < 13; i++) {
    check(false);
    before += covered;
  }
  EXPECT_GT(before, 0);
  EXPECT_FALSE(clock.display.is_busy());
  clock.run(8000 + 2000);
  for (int i = 0; i < 11; i++)
    check(true);
  // then the other faces come again
  clock.run(15000);
  covered = 0;
  for (int i = 0; i < 3; i++) {
    const int sum = covered;
    check(false);
    covered += sum;
  }
  EXPECT_GT(covered, 0);
}

TEST(CountdownEnd, TheAutomaticCleaningGivesWay) {
  // after the rest at the start of the clock
  for (const uint32_t start : {339, 380}) {
    LoopClock clock = countdown_clock(400);
    clock.display.set_automatic_cleaning(true);
    clock.run(start * 1000);
    clock.display.clean_if_neglected(1, 5, 100, clock.now);
    // 60 s before the end it stops, and with 20 s left none starts
    EXPECT_EQ(clock.display.is_protecting(), start == 339);
    clock.run(1000);
    EXPECT_FALSE(clock.display.is_protecting());
    EXPECT_FALSE(clock.picture.cleaning);
  }
}

TEST(CountdownEnd, ARunningTurnEndsInTime) {
  LoopClock clock = countdown_clock(80);
  clock.display.set_display_interval(0);
  clock.display.set_display_second(45);
  clock.display.set_humidity(50);
  clock.display.set_extra_face(Face::HUMIDITY, true);
  clock.display.set_extra_face(Face::UNIX, true);
  clock.display.set_faces_per_turn(5);
  clock.display.set_extra_face_duration(Face::HUMIDITY, 100);
  clock.run(6000);
  EXPECT_EQ(clock.picture.digits, number_digits(50, 2));
  clock.run(14100);
  EXPECT_EQ(get_seconds(clock.picture.digits), 59);
}

TEST(CountdownEnd, WhatSomebodyAsksForStillGoesFirst) {
  LoopClock clock = countdown_clock(30);
  ASSERT_TRUE(clock.display.show_text("42", 2000, clock.now));
  clock.run(100);
  EXPECT_EQ(clock.picture.digits, number_digits(42, 2));
  clock.run(2000);
  ASSERT_TRUE(clock.display.show_values("unix_time", 2000, clock.now));
  clock.run(1000);
  EXPECT_EQ(clock.picture.digits[0], 0);
  EXPECT_NE(clock.picture.digits[1], 0);
  clock.run(1500);
  EXPECT_EQ(get_seconds(clock.picture.digits), 25);
}

TEST(CountdownEnd, TheTargetStaysUntilItIsOver) {
  ClockDisplay display;
  EXPECT_FALSE(display.is_countdown_over(1000, 1059));
  EXPECT_TRUE(display.is_countdown_over(1000, 1060));
  display.set_countdown_count_up(600);
  EXPECT_FALSE(display.is_countdown_over(1000, 1599));
  EXPECT_TRUE(display.is_countdown_over(1000, 1600));
}
