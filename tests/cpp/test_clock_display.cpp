#include <gtest/gtest.h>

#include "clock_display.h"

using namespace esphome::nixie_tubes;

constexpr LitTimes all_lit(uint16_t lit_us) { return {lit_us, lit_us, lit_us, lit_us, lit_us, lit_us}; }

/// Switched on, after the animation
ClockDisplay awake_display() {
  ClockDisplay display;
  display.set_awake(true, 0U - WAKE_MS);
  display.get_picture(0);
  return display;
}

TEST(ClockDisplay, IsDarkAtFirst) {
  ClockDisplay display;
  const Picture picture = display.get_picture(0);
  EXPECT_EQ(picture.digits, all_tubes(BLANK));
  EXPECT_EQ(picture.lit_us, all_lit(0));
  EXPECT_EQ(picture.only_tube, TUBE_COUNT);
  EXPECT_EQ(display.get_dots_level(), 0.0f);
}

TEST(ClockDisplay, ShowsTheTime) {
  ClockDisplay display = awake_display();
  display.set_brightness(1.0f);
  display.set_time(23, 5, 48, 0);
  const Picture picture = display.get_picture(0);
  EXPECT_EQ(picture.digits, (Digits{2, 3, 0, 5, 4, 8}));
  EXPECT_EQ(picture.lit_us, all_lit(SLOT_US));
  EXPECT_FALSE(display.is_animating());

  display.clear(1000);
  EXPECT_EQ(display.get_picture(1000).digits, all_tubes(BLANK));
  EXPECT_EQ(display.get_dots_level(), 0.0f);
}

TEST(ClockDisplay, EvensOutTheTubes) {
  ClockDisplay display = awake_display();
  display.set_brightness(1.0f);
  display.set_tube_scale(1, 0.8f);
  display.set_tube_scale(TUBE_COUNT, 0.5f);  // ignored
  EXPECT_EQ(display.get_picture(0).lit_us, (LitTimes{SLOT_US, 800, SLOT_US, SLOT_US, SLOT_US, SLOT_US}));
  display.set_brightness(0.0f);
  EXPECT_EQ(display.get_picture(0).lit_us, all_lit(0));
}

TEST(ClockDisplay, DotsBlinkWithTheirOwnBrightness) {
  ClockDisplay display = awake_display();
  display.set_brightness(0.5f);
  display.set_time(12, 0, 2, 0);
  EXPECT_FLOAT_EQ(display.get_dots_level(), 0.55f);
  display.set_dots_scale(0.5f);
  EXPECT_FLOAT_EQ(display.get_dots_level(), 0.275f);
  display.set_time(12, 0, 3, 1000);
  EXPECT_EQ(display.get_dots_level(), 0.0f);
  display.set_time(12, 0, 4, 2000);
  display.set_brightness(0.0f);
  EXPECT_EQ(display.get_dots_level(), 0.0f);
}

TEST(ClockDisplay, FlipsTheChangedDigits) {
  ClockDisplay display = awake_display();
  display.set_time(12, 0, 1, 0);
  display.set_digit_effect(Effect::FLIP_ALL);
  display.set_time(12, 0, 2, 1000);
  EXPECT_EQ(display.get_picture(1360).digits, (Digits{1, 2, 0, 0, 0, 7}));
  EXPECT_TRUE(display.is_animating());
  EXPECT_EQ(display.get_picture(1500).digits, (Digits{1, 2, 0, 0, 0, 2}));
  EXPECT_FALSE(display.is_animating());
}

TEST(ClockDisplay, MovesTheWholeDisplayAtTheInterval) {
  ClockDisplay display = awake_display();
  display.set_digit_effect(Effect::FLIP_ALL);
  display.set_display_effect(Effect::SHIFT_LEFT);
  display.set_display_effect_interval(1);
  display.set_time(12, 34, 29, 0);
  display.get_picture(900);
  display.set_time(12, 34, 30, 1000);
  EXPECT_EQ(display.get_picture(1000).digits, (Digits{2, 3, 4, 2, 9, BLANK}));
  EXPECT_EQ(display.get_picture(1600).digits, (Digits{1, 2, 3, 4, 3, 0}));
  // the next second has the effect of the digits again
  display.set_time(12, 34, 31, 2000);
  EXPECT_EQ(display.get_picture(2000).digits, (Digits{1, 2, 3, 4, 3, 0}));
  EXPECT_EQ(display.get_picture(2450).digits, (Digits{1, 2, 3, 4, 3, 9}));
}

TEST(ClockDisplay, CalibratesWithTheSameDigitAndSteadyDots) {
  ClockDisplay display = awake_display();
  display.set_brightness(1.0f);
  display.set_tube_scale(0, 0.5f);
  display.set_time(12, 0, 1, 0);
  display.set_calibrating(true);
  EXPECT_TRUE(display.is_calibrating());
  EXPECT_EQ(display.get_picture(0).digits, all_tubes(8));
  EXPECT_EQ(display.get_picture(0).lit_us[0], 500);
  EXPECT_EQ(display.get_dots_level(), 1.0f);
  display.set_calibrating(false);
  EXPECT_EQ(display.get_picture(0).digits, (Digits{1, 2, 0, 0, 0, 1}));
  EXPECT_EQ(display.get_dots_level(), 0.0f);
}

TEST(ClockDisplay, ProtectionLightsTheTubesFullyEvenWhenOff) {
  ClockDisplay display;
  display.set_tube_scale(0, 0.5f);
  display.set_calibrating(true);
  display.start_protection(TUBE_COUNT, BLANK, 60000, 0);
  EXPECT_TRUE(display.is_protecting());
  Picture picture = display.get_picture(3000);
  EXPECT_EQ(picture.digits, all_tubes(3));
  EXPECT_EQ(picture.lit_us, all_lit(SLOT_US));
  EXPECT_EQ(picture.only_tube, TUBE_COUNT);
  display.set_awake(true, 3000);
  display.set_brightness(1.0f);
  EXPECT_EQ(display.get_dots_level(), 0.0f);

  display.start_protection(4, 6, 60000, 0);
  picture = display.get_picture(3000);
  EXPECT_EQ(picture.digits[4], 6);
  EXPECT_EQ(picture.only_tube, 4);
  display.stop_protection();
  EXPECT_FALSE(display.is_protecting());
  EXPECT_EQ(display.get_picture(3000).only_tube, TUBE_COUNT);
}

TEST(ClockDisplay, WakesUpAndFallsAsleep) {
  ClockDisplay display;
  const Digits time{1, 2, 3, 4, 5, 0};
  display.set_time(12, 34, 50, 0);
  display.set_awake(true, 0);
  display.set_brightness(1.0f);
  EXPECT_EQ(display.get_picture(250).digits, wake_frame(time, 250));
  EXPECT_TRUE(display.is_animating());
  EXPECT_EQ(display.get_picture(WAKE_MS).digits, time);
  EXPECT_FALSE(display.is_animating());

  // backwards, with the brightness from before although the light fades
  display.set_awake(false, 10000);
  display.set_brightness(0.3f);
  display.set_awake(false, 10100);
  EXPECT_EQ(display.get_picture(10000).digits, time);
  EXPECT_EQ(display.get_picture(10800).digits, wake_frame(time, 700));
  EXPECT_EQ(display.get_picture(10800).lit_us, all_lit(SLOT_US));
  EXPECT_GT(display.get_dots_level(), 0.0f);
  EXPECT_TRUE(display.is_animating());
  // dark afterwards, also when the light still fades
  EXPECT_EQ(display.get_picture(10000 + WAKE_MS).lit_us, all_lit(0));
  EXPECT_EQ(display.get_dots_level(), 0.0f);
  EXPECT_FALSE(display.is_animating());
}

TEST(ClockDisplay, TurnsAroundInTheMiddleOfTheAnimation) {
  ClockDisplay display = awake_display();
  const Digits time{1, 2, 3, 4, 5, 0};
  display.set_brightness(1.0f);
  display.set_time(12, 34, 50, 0);
  display.set_awake(false, 1000);
  const Digits before = display.get_picture(1400).digits;
  EXPECT_EQ(before, wake_frame(time, 1100));
  display.set_awake(true, 1400);
  EXPECT_EQ(display.get_picture(1400).digits, before);
  EXPECT_EQ(display.get_picture(1800).digits, time);
}

TEST(HourBeep, OncePerHour) {
  HourBeep beep;
  EXPECT_FALSE(beep.due(11, 59));
  EXPECT_TRUE(beep.due(12, 0));
  EXPECT_FALSE(beep.due(12, 0));
  EXPECT_FALSE(beep.due(12, 1));
  EXPECT_TRUE(beep.due(13, 0));
}
