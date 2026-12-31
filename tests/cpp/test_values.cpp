#include <gtest/gtest.h>

#include "clock_display.h"

using namespace esphome::nixie_tubes;

constexpr uint8_t _ = BLANK;
constexpr Digits TIME{1, 8, 0, 0, 0, 0};

/// Shows 18:00:00 at 0 ms, and nothing by itself
static ClockDisplay clock_with_values() {
  ClockDisplay display;
  display.set_brightness(1.0f);
  display.set_awake(true, 0U - 1500);
  display.set_date(24, 12, 2026);
  display.set_temperature(21.6f);
  display.set_pressure(1013.4f);
  display.set_humidity(34.6f);
  display.set_time(18, 0, 0, 0, 1798000007);
  display.get_picture(0);
  return display;
}

TEST(ParseValues, ReadsNames) {
  ValueList list;
  ASSERT_TRUE(parse_values(" temperature ,binary", list));
  EXPECT_EQ(list.size, 2);
  EXPECT_EQ(list.choices[0].value, Value::TEMPERATURE);
  EXPECT_EQ(list.choices[1].value, Value::FACE);
  EXPECT_EQ(list.choices[1].face, Face::BINARY);
  EXPECT_TRUE(parse_values("date,date,date,date,date,date,date,date,date,date", list));
  EXPECT_EQ(list.size, 10);
}

TEST(ParseValues, RefusesTheRest) {
  for (const char *invalid : {"", " ", "time", "Date", "date,", ",date", "date humidity", "date,x", "date,date,date,date,date,date,date,date,date,date,date"}) {
    ValueList list;
    EXPECT_FALSE(parse_values(invalid, list)) << invalid;
    EXPECT_EQ(list.size, 0) << invalid;
  }
}

TEST(ShowValues, WorksForAllThatAreSwitchedOff) {
  struct Case {
    const char *name;
    Digits digits;
    float dots;
  };
  for (const Case &c : {Case{"date", {2, 4, 1, 2, 2, 6}, 1.0f}, Case{"temperature", {_, _, 2, 2, _, _}, 0.0f},
                        Case{"pressure", {_, _, 1, 0, 1, 3}, 0.0f}, Case{"humidity", {_, _, _, _, 3, 5}, 0.0f},
                        Case{"percent", {7, 5, 0, 0, 0, 0}, 1.0f}, Case{"seconds_left", {_, 2, 1, 6, 0, 0}, 0.0f},
                        Case{"unix_time", {0, 0, 0, 0, 0, 7}, 0.0f}, Case{"binary", {0, 1, 0, 0, 1, 0}, 1.0f},
                        Case{"countdown", {0, 0, 0, 0, 0, 3}, 1.0f}, Case{"count_up", {0, 0, 0, 0, 0, 7}, 1.0f},
                        Case{"number", {_, 1, 2, 3, 4, 5}, 1.0f}}) {
    ClockDisplay display = clock_with_values();
    display.set_countdown_target(1798000010);
    display.set_count_up_start(1798000000);
    display.set_number(12345);
    display.set_number_dot(0, true);
    ASSERT_TRUE(display.show_values(c.name, 5000, 0)) << c.name;
    EXPECT_EQ(display.get_picture(0).digits, c.digits) << c.name;
    EXPECT_EQ(display.get_dot_level(0, 0), c.dots) << c.name;
    display.get_picture(4999);
    EXPECT_NE(display.get_picture(4999).digits, TIME) << c.name;
    EXPECT_EQ(display.get_picture(5000).digits, TIME) << c.name;
  }
}

TEST(ShowValues, UsesTheChosenFormat) {
  ClockDisplay display = clock_with_values();
  display.set_date_format(DateFormat::MONTH_FIRST);
  display.set_temperature_unit(TemperatureUnit::FAHRENHEIT);
  display.set_pressure_unit(PressureUnit::INHG);
  ASSERT_TRUE(display.show_values("date,temperature,pressure", 1000, 0));
  EXPECT_EQ(display.get_picture(0).digits, (Digits{1, 2, 2, 4, 2, 6}));
  EXPECT_EQ(display.get_picture(1000).digits, (Digits{_, _, 7, 1, _, _}));
  EXPECT_EQ(display.get_picture(2000).digits, (Digits{_, _, _, _, 3, 0}));
  // the other values of the schedule don't follow
  EXPECT_EQ(display.get_picture(3000).digits, TIME);
}

TEST(ShowValues, SkipsAValueThatGotLost) {
  ClockDisplay display = clock_with_values();
  ASSERT_TRUE(display.show_values("date,temperature,humidity", 1000, 0));
  display.set_temperature(NAN);
  EXPECT_EQ(display.get_picture(1000).digits, (Digits{_, _, _, _, 3, 5}));
}

TEST(ShowValues, RefusesWhatTheClockCannotShow) {
  ClockDisplay display = clock_with_values();
  display.set_temperature(-3.0f);
  display.set_pressure(NAN);
  display.set_humidity(NAN);
  for (const char *names : {"temperature", "pressure", "humidity", "countdown", "count_up", "date,temperature", "x"}) {
    EXPECT_FALSE(display.show_values(names, 1000, 0)) << names;
    EXPECT_EQ(display.get_picture(0).digits, TIME) << names;
  }
  display.set_temperature(NAN);
  EXPECT_FALSE(display.show_values("temperature", 1000, 0));
}

TEST(ShowValues, WorksWithoutTheTime) {
  ClockDisplay display = clock_with_values();
  display.clear(100);
  EXPECT_FALSE(display.show_values("date", 1000, 100));
  EXPECT_FALSE(display.show_values("binary", 1000, 100));
  ASSERT_TRUE(display.show_values("humidity", 1000, 100));
  display.clear(200);
  EXPECT_EQ(display.get_picture(200).digits, (Digits{_, _, _, _, 3, 5}));
  EXPECT_EQ(display.get_picture(1100).digits, all_tubes(BLANK));
}

TEST(ShowValues, TheLastCommandWins) {
  ClockDisplay display = clock_with_values();
  EXPECT_TRUE(display.show_values("", 1000, 0));
  EXPECT_EQ(display.get_picture(0).digits, TIME);
  display.show_text("42", 0, 0);
  // an empty list only ends values
  EXPECT_TRUE(display.show_values("", 1000, 0));
  EXPECT_EQ(display.get_picture(0).digits, number_digits(42, 2));
  ASSERT_TRUE(display.show_values("date,humidity", 1000, 0));
  EXPECT_EQ(display.get_picture(0).digits, (Digits{2, 4, 1, 2, 2, 6}));
  display.show_text("42", 1000, 500);
  EXPECT_EQ(display.get_picture(1500).digits, TIME);
  ASSERT_TRUE(display.show_values("date", 1000, 2000));
  EXPECT_TRUE(display.show_values("", 1000, 2100));
  EXPECT_EQ(display.get_picture(2100).digits, TIME);
}

TEST(ShowValues, TheTimerGoesOnInTheBackground) {
  ClockDisplay display = clock_with_values();
  display.start_timer(60, 0);
  ASSERT_TRUE(display.show_values("humidity", 1000, 0));
  EXPECT_EQ(display.get_picture(500).digits, (Digits{_, _, _, _, 3, 5}));
  EXPECT_EQ(display.get_picture(1000).digits, (Digits{0, 0, 0, 0, 5, 9}));
}
