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

TEST(Text, ShowsLettersAsSimilarDigits) {
  auto digits = [](const char *text) {
    Text parsed;
    EXPECT_TRUE(parse_text(text, parsed)) << text;
    return parsed.digits;
  };
  EXPECT_EQ(digits("LEET"), (Digits{_, _, 1, 3, 3, 7}));
  EXPECT_EQ(digits("best"), (Digits{_, _, 8, 3, 5, 7}));
  EXPECT_EQ(digits("OIZEAS"), (Digits{0, 1, 2, 3, 4, 5}));
  EXPECT_EQ(digits("GTBgQ1"), (Digits{6, 7, 8, 9, 9, 1}));
  EXPECT_EQ(digits("oilzq"), (Digits{_, 0, 1, 1, 2, 9}));
}

TEST(Text, RefusesWhatTheClockCannotShow) {
  for (const char *invalid : {"1234567", "12x", "HELLO", "off", "unknown", "LEETLEET", "-5", "1:2", "12:", "12::34", ":123456", "12/34"}) {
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
  EXPECT_EQ(display.get_dot_level(0, 5999), 0.0f);
  EXPECT_EQ(display.get_dot_level(1, 5999), 1.0f);
  display.set_time(12, 35, 2, 5999);
  EXPECT_EQ(display.get_picture(6000).digits, (Digits{1, 2, 3, 5, 0, 2}));
  EXPECT_EQ(display.get_dot_level(0, 6000), 1.0f);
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
  display.set_extra_face(Face::HUMIDITY, true);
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
  EXPECT_EQ(display.get_dot_level(0, 0), 0.0f);
}

TEST(Choice, IsOneDigitOrAll) {
  uint8_t out = 42;
  for (const char *invalid : {"", "0", "7", "12", "a", "ALL", " 1", "-1"})
    EXPECT_FALSE(parse_choice(invalid, 1, 6, out)) << invalid;
  EXPECT_EQ(out, 42);
  EXPECT_TRUE(parse_choice("1", 1, 6, out));
  EXPECT_EQ(out, 1);
  EXPECT_TRUE(parse_choice("6", 1, 6, out));
  EXPECT_EQ(out, 6);
  for (const char *all : {"all", "All"}) {
    out = 0;
    EXPECT_TRUE(parse_choice(all, 1, 6, out));
    EXPECT_EQ(out, ALL);
  }
}

TEST(RequestProtection, LightsWhatWasAskedFor) {
  ClockDisplay display = clock_with_time();
  ASSERT_TRUE(display.request_protection("3", "0", 2, 1000));
  Picture picture = display.get_picture(1000 + 119999);
  EXPECT_EQ(picture.only_tube, 2);
  EXPECT_EQ(picture.digits, all_tubes(0));
  EXPECT_NE(display.get_picture(1000 + 120000).digits, all_tubes(0));
  EXPECT_FALSE(display.is_protecting());

  ASSERT_TRUE(display.request_protection("all", "all", 720, 0));
  picture = display.get_picture(4000);
  EXPECT_EQ(picture.only_tube, TUBE_COUNT);
  EXPECT_EQ(picture.digits, all_tubes(4));
  display.get_picture(720 * 60000 - 1);
  EXPECT_TRUE(display.is_protecting());
}

TEST(RequestProtection, RefusesWhatIsNotPossible) {
  ClockDisplay display = clock_with_time();
  EXPECT_FALSE(display.request_protection("7", "0", 1, 0));
  EXPECT_FALSE(display.request_protection("1", "10", 1, 0));
  EXPECT_FALSE(display.request_protection("1", "0", 0, 0));
  EXPECT_FALSE(display.request_protection("1", "0", 721, 0));
  EXPECT_FALSE(display.is_protecting());
}
