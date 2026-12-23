#include <gtest/gtest.h>

#include "clock_display.h"

using namespace esphome::nixie_tubes;

constexpr uint8_t _ = BLANK;
using Dots = std::array<bool, 2>;

/// Switched on with full brightness, shows 12:34:56
static ClockDisplay clock_with_time() {
  ClockDisplay display;
  display.set_brightness(1.0f);
  display.set_awake(true, 0U - 1500);
  display.set_time(12, 34, 56, 0);
  display.get_picture(0);
  return display;
}
constexpr Digits TIME{1, 2, 3, 4, 5, 6};

TEST(Text, IsAlignedToTheRight) {
  struct Case {
    const char *text;
    Digits digits;
    Dots dots;
  };
  for (const Case &c : {Case{"", {_, _, _, _, _, _}, {false, false}}, Case{"42", {_, _, _, _, 4, 2}, {false, false}},
                        Case{"42    ", {4, 2, _, _, _, _}, {false, false}}, Case{"7:30", {_, _, _, 7, 3, 0}, {false, true}},
                        Case{"12:34:56", {1, 2, 3, 4, 5, 6}, {true, true}}, Case{"21.5009", {2, 1, 5, 0, 0, 9}, {true, false}},
                        Case{":  :  ", {_, _, _, _, _, _}, {true, true}}, Case{"1 3", {_, _, _, 1, _, 3}, {false, false}}}) {
    Text text;
    ASSERT_TRUE(parse_text(c.text, text)) << c.text;
    EXPECT_EQ(text.digits, c.digits) << c.text;
    EXPECT_EQ(text.dots, c.dots) << c.text;
  }
}

TEST(Text, RefusesWhatTheClockCannotShow) {
  for (const char *invalid : {"1234567", "12a", "-5", "1:2", "12:", "12::34", ":123456", "12/34"}) {
    Text text;
    text.digits = TIME;
    EXPECT_FALSE(parse_text(invalid, text)) << invalid;
    EXPECT_EQ(text.digits, TIME) << invalid;
  }
}

TEST(ShowText, ReplacesTheTimeForItsDuration) {
  ClockDisplay display = clock_with_time();
  EXPECT_TRUE(display.show_text("7:30", 5000, 1000));
  display.set_time(12, 34, 57, 1000);
  EXPECT_EQ(display.get_picture(5999).digits, (Digits{_, _, _, 7, 3, 0}));
  // steady, also in seconds without dots
  EXPECT_EQ(display.get_dots_level(0, 5999), 0.0f);
  EXPECT_EQ(display.get_dots_level(1, 5999), 1.0f);
  display.set_time(12, 35, 2, 5999);
  EXPECT_EQ(display.get_picture(6000).digits, (Digits{1, 2, 3, 5, 0, 2}));
  EXPECT_EQ(display.get_dots_level(0, 6000), 1.0f);
}

TEST(ShowText, StaysWithoutADurationUntilAnEmptyText) {
  ClockDisplay display = clock_with_time();
  EXPECT_TRUE(display.show_text("", 0, 0));
  EXPECT_EQ(display.get_picture(0).digits, TIME);
  EXPECT_TRUE(display.show_text("42", 0, 0));
  EXPECT_EQ(display.get_picture(100000000).digits, (Digits{_, _, _, _, 4, 2}));
  EXPECT_FALSE(display.show_text("error", 1000, 100000000));
  EXPECT_EQ(display.get_picture(100002000).digits, (Digits{_, _, _, _, 4, 2}));
  EXPECT_TRUE(display.show_text("", 0, 100002000));
  EXPECT_EQ(display.get_picture(100002000).digits, TIME);
}

TEST(ShowText, UsesTheEffects) {
  ClockDisplay display = clock_with_time();
  display.set_display_effect(Effect::FLIP_ALL);
  display.show_text("111111", 0, 0);
  EXPECT_EQ(display.get_picture(200).digits, all_tubes(4));
  EXPECT_EQ(display.get_picture(500).digits, all_tubes(1));
  // without a digit effect the next text comes at once
  display.show_text("111112", 0, 600);
  EXPECT_EQ(display.get_picture(600).digits, (Digits{1, 1, 1, 1, 1, 2}));
  display.set_digit_effect(Effect::FLIP_ALL);
  display.show_text("111113", 0, 700);
  EXPECT_EQ(display.get_picture(900).digits, (Digits{1, 1, 1, 1, 1, 4}));
}

TEST(ShowText, GoesBeforeTheValuesAndDoesNotNeedTheTime) {
  ClockDisplay display = clock_with_time();
  display.set_show_humidity(true);
  display.set_humidity(50.0f);
  display.set_time(12, 34, 30, 0);
  EXPECT_EQ(display.get_picture(0).digits, (Digits{_, _, _, _, 5, 0}));
  display.show_text("1", 60000, 1000);
  display.set_time(12, 35, 0, 30000);
  EXPECT_EQ(display.get_picture(30000).digits, (Digits{_, _, _, _, _, 1}));
  display.clear(40000);
  EXPECT_EQ(display.get_picture(40000).digits, (Digits{_, _, _, _, _, 1}));
  EXPECT_EQ(display.get_picture(61000).digits, all_tubes(BLANK));
}

TEST(ShowText, StaysDarkWhileTheTubesAreOff) {
  ClockDisplay display;
  EXPECT_TRUE(display.show_text("12:34:56", 0, 0));
  EXPECT_FALSE(display.is_lit(0));
  EXPECT_EQ(display.get_dots_level(0, 0), 0.0f);
}
