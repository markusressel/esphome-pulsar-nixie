#include <gtest/gtest.h>

#include "clock_display.h"

using namespace esphome::nixie_tubes;

constexpr uint8_t _ = BLANK;
constexpr Digits TIME{1, 2, 3, 4, 5, 6};
constexpr Digits ZEROS{0, 0, 0, 0, 0, 0};

/// Switched on with full brightness, shows 12:34:56
static ClockDisplay clock_with_time() {
  ClockDisplay display;
  display.set_brightness(1.0f);
  display.set_awake(true, 0U - 1500);
  display.set_time(12, 34, 56, 0);
  display.get_picture(0);
  return display;
}

TEST(Timer, CountsDownEndsOnceAndGivesTheTimeBack) {
  ClockDisplay display = clock_with_time();
  EXPECT_FALSE(display.is_timer_active());
  EXPECT_FALSE(display.update_timer(0));
  display.set_timer_end(5000);
  display.set_timer_blink(false);
  ASSERT_TRUE(display.start_timer(3661, 1000));
  EXPECT_TRUE(display.is_timer_active());
  EXPECT_EQ(display.get_picture(1000).digits, (Digits{0, 1, 0, 1, 0, 1}));
  EXPECT_EQ(display.get_dot_level(0, 1000), 0.0f);
  // the time goes on in the background
  display.set_time(12, 34, 57, 1500);
  EXPECT_EQ(display.get_picture(1999).digits, (Digits{0, 1, 0, 1, 0, 1}));
  EXPECT_EQ(display.get_picture(2000).digits, (Digits{0, 1, 0, 1, 0, 0}));
  EXPECT_EQ(display.get_dot_level(0, 2000), 1.0f);

  const uint32_t end = 1000 + 3661000;
  EXPECT_FALSE(display.update_timer(end - 1));
  EXPECT_EQ(display.get_picture(end - 1).digits, (Digits{0, 0, 0, 0, 0, 1}));
  EXPECT_EQ(display.get_picture(end).digits, ZEROS);
  EXPECT_TRUE(display.update_timer(end + 10));
  EXPECT_FALSE(display.update_timer(end + 20));
  EXPECT_EQ(display.get_picture(end + 5009).digits, ZEROS);
  EXPECT_FALSE(display.update_timer(end + 5009));
  EXPECT_TRUE(display.is_timer_active());
  display.set_time(1, 35, 58, end + 5009);
  EXPECT_FALSE(display.update_timer(end + 5010));
  EXPECT_FALSE(display.is_timer_active());
  EXPECT_EQ(display.get_picture(end + 5010).digits, (Digits{0, 1, 3, 5, 5, 8}));
}

TEST(Timer, BlinksAtTheEnd) {
  ClockDisplay display = clock_with_time();
  display.start_timer(1, 0);
  EXPECT_EQ(display.get_picture(600).digits, (Digits{0, 0, 0, 0, 0, 1}));
  EXPECT_TRUE(display.update_timer(1000));
  EXPECT_EQ(display.get_picture(1000).digits, ZEROS);
  EXPECT_EQ(display.get_dot_level(0, 1499), 1.0f);
  EXPECT_EQ(display.get_picture(1500).digits, all_tubes(BLANK));
  EXPECT_EQ(display.get_dot_level(0, 1500), 0.0f);
  EXPECT_EQ(display.get_picture(2000).digits, ZEROS);
  // a text doesn't blink
  display.show_text("42", 1000, 2500);
  EXPECT_EQ(display.get_picture(2500).digits, (Digits{_, _, _, _, 4, 2}));
  // 30 s by default, and the time doesn't blink either
  EXPECT_FALSE(display.update_timer(30999));
  EXPECT_TRUE(display.is_timer_active());
  EXPECT_FALSE(display.update_timer(31500));
  EXPECT_FALSE(display.is_timer_active());
  EXPECT_EQ(display.get_picture(31500).digits, TIME);
}

TEST(Timer, RefusesWhatTheClockCannotShow) {
  ClockDisplay display = clock_with_time();
  EXPECT_FALSE(display.start_timer(0, 0));
  EXPECT_FALSE(display.start_timer(360000, 0));
  EXPECT_FALSE(display.is_timer_active());
  EXPECT_TRUE(display.start_timer(359999, 0));
  EXPECT_EQ(display.get_picture(0).digits, (Digits{9, 9, 5, 9, 5, 9}));
}

TEST(Timer, WorksWhenTheMillisecondsWrapAround) {
  ClockDisplay display = clock_with_time();
  const uint32_t start = 0U - 1000;
  display.start_timer(3, start);
  EXPECT_FALSE(display.update_timer(start + 2999));
  EXPECT_EQ(display.get_picture(start + 2500).digits, (Digits{0, 0, 0, 0, 0, 1}));
  EXPECT_TRUE(display.update_timer(start + 3000));
}

TEST(Timer, CanBeStoppedAndStartedAgain) {
  ClockDisplay display = clock_with_time();
  display.stop_timer(0);
  EXPECT_EQ(display.get_picture(0).digits, TIME);
  display.start_timer(10, 0);
  display.stop_timer(500);
  EXPECT_EQ(display.get_picture(500).digits, TIME);
  EXPECT_FALSE(display.update_timer(20000));
  // during the zeros
  display.start_timer(1, 30000);
  EXPECT_TRUE(display.update_timer(31000));
  display.start_timer(20, 32000);
  EXPECT_FALSE(display.update_timer(40000));
  EXPECT_EQ(display.get_picture(40000).digits, (Digits{0, 0, 0, 0, 1, 2}));
}

TEST(Timer, UsesTheEffects) {
  ClockDisplay display = clock_with_time();
  display.set_display_effect(Effect::FLIP_ALL);
  display.set_digit_effect(Effect::FLIP_ALL);
  display.start_timer(10, 0);
  EXPECT_EQ(display.get_picture(200).digits, all_tubes(4));
  auto run = [&display](uint32_t from, uint32_t to) {
    for (uint32_t now = from; now < to; now += 10)
      display.get_picture(now);
    return display.get_picture(to).digits;
  };
  EXPECT_EQ(run(210, 490), all_tubes(9));
  // the first second of the timer goes on right after it
  EXPECT_EQ(run(500, 700), (Digits{0, 0, 0, 0, 4, 4}));
  EXPECT_EQ(run(710, 1000), (Digits{0, 0, 0, 0, 0, 9}));
  EXPECT_EQ(run(1010, 1700), (Digits{0, 0, 0, 0, 0, 4}));
  EXPECT_EQ(run(1710, 2000), (Digits{0, 0, 0, 0, 0, 8}));
}

TEST(Timer, TheEffectEndsWhenTheSecondChanges) {
  ClockDisplay display = clock_with_time();
  display.set_digit_effect(Effect::FLIP_SEQUENCE);
  display.start_timer(3, 0);
  auto run = [&display](uint32_t from, uint32_t to) {
    for (uint32_t now = from; now < to; now += 10) {
      display.get_picture(now);
      display.update_timer(now);
    }
    return display.get_picture(to).digits;
  };
  EXPECT_EQ(run(0, 890), (Digits{0, 0, 0, 0, 0, 3}));
  EXPECT_FALSE(display.is_animating());
  // the time doesn't disturb it
  display.set_time(12, 34, 57, 895);
  EXPECT_EQ(run(900, 950), (Digits{0, 0, 0, 0, 0, 5}));
  display.set_time(12, 34, 58, 955);
  EXPECT_EQ(run(960, 1000), (Digits{0, 0, 0, 0, 0, 2}));
  EXPECT_FALSE(display.is_animating());
  EXPECT_EQ(display.get_dot_level(0, 1000), 1.0f);
  EXPECT_EQ(run(1000, 1890), (Digits{0, 0, 0, 0, 0, 2}));
  EXPECT_EQ(run(1900, 2000), (Digits{0, 0, 0, 0, 0, 1}));
  EXPECT_EQ(run(2000, 2950), (Digits{0, 0, 0, 0, 0, 5}));
  EXPECT_FALSE(display.update_timer(2999));
  EXPECT_EQ(run(2960, 3000), ZEROS);
  EXPECT_FALSE(display.is_animating());
  EXPECT_TRUE(display.update_timer(3000));
  EXPECT_EQ(run(3010, 3400), ZEROS);
}

TEST(Timer, TheEffectWorksWhenTheMillisecondsWrapAround) {
  // the wrap-around comes in the middle of the effect
  ClockDisplay display = clock_with_time();
  display.set_digit_effect(Effect::FLIP_ALL);
  const uint32_t start = 0U - 750;
  display.start_timer(3, start);
  for (uint32_t t = 0; t < 1000; t += 10) {
    const uint8_t digit = t < 500 ? 3 : (t - 500) / 50;
    EXPECT_EQ(display.get_picture(start + t).digits, (Digits{0, 0, 0, 0, 0, digit})) << t;
  }
  EXPECT_EQ(display.get_picture(start + 1000).digits, (Digits{0, 0, 0, 0, 0, 2}));
}

TEST(Timer, ATextShowsUpInBetween) {
  ClockDisplay display = clock_with_time();
  display.start_timer(60, 0);
  display.get_picture(0);
  display.show_text("42", 2000, 1000);
  EXPECT_EQ(display.get_picture(2999).digits, (Digits{_, _, _, _, 4, 2}));
  EXPECT_EQ(display.get_picture(3000).digits, (Digits{0, 0, 0, 0, 5, 7}));
  // stopping or running out doesn't end the text
  display.show_text("42", 0, 4000);
  EXPECT_TRUE(display.update_timer(60000));
  display.stop_timer(61000);
  EXPECT_EQ(display.get_picture(61000).digits, (Digits{_, _, _, _, 4, 2}));
  // but a new timer does
  display.start_timer(5, 62000);
  EXPECT_EQ(display.get_picture(62000).digits, (Digits{0, 0, 0, 0, 0, 5}));
}

TEST(Timer, TheValuesWaitAndItDoesNotNeedTheTime) {
  ClockDisplay display = clock_with_time();
  display.set_extra_face(Face::HUMIDITY, true);
  display.set_humidity(50.0f);
  display.start_timer(60, 0);
  display.set_time(12, 35, 0, 4000);
  EXPECT_EQ(display.get_picture(4000).digits, (Digits{0, 0, 0, 0, 5, 6}));
  display.clear(5000);
  EXPECT_EQ(display.get_picture(5000).digits, (Digits{0, 0, 0, 0, 5, 5}));
  display.stop_timer(6000);
  EXPECT_EQ(display.get_picture(6000).digits, all_tubes(BLANK));
}

TEST(Timer, RunsWhileTheTubesAreOff) {
  ClockDisplay display;
  display.start_timer(5, 0);
  EXPECT_FALSE(display.is_lit(1000));
  EXPECT_TRUE(display.update_timer(5000));
}

TEST(HourFormat, TwelveHours) {
  ClockDisplay display = clock_with_time();
  display.set_twelve_hours(true);
  display.set_leading_zero(LeadingZero::SHOW);
  struct Case {
    uint8_t hour, shown;
  };
  for (const Case &c : {Case{0, 12}, Case{1, 1}, Case{11, 11}, Case{12, 12}, Case{13, 1}, Case{23, 11}}) {
    display.set_time(c.hour, 0, 0, 0);
    EXPECT_EQ(display.get_picture(0).digits, digit_pairs(c.shown, 0, 0)) << int(c.hour);
  }
  display.set_twelve_hours(false);
  display.set_time(23, 0, 0, 0);
  EXPECT_EQ(display.get_picture(0).digits, digit_pairs(23, 0, 0));
}

TEST(Date, ComesBeforeTheOtherValuesWithSteadyDots) {
  ClockDisplay display = clock_with_time();
  display.set_date(24, 12, 2026);
  display.set_faces_per_turn(2);
  display.set_extra_face(Face::DATE, true);
  display.set_extra_face(Face::HUMIDITY, true);
  display.set_humidity(50.0f);
  display.set_time(12, 34, 59, 0);
  EXPECT_EQ(display.get_picture(0).digits, (Digits{1, 2, 3, 4, 5, 9}));
  display.set_time(12, 35, 0, 1000);
  EXPECT_EQ(display.get_picture(1000).digits, (Digits{2, 4, 1, 2, 2, 6}));
  display.set_time(12, 35, 1, 2000);
  EXPECT_EQ(display.get_dot_level(0, 2000), 1.0f);
  EXPECT_EQ(display.get_dot_level(1, 2000), 1.0f);
  EXPECT_EQ(display.get_picture(3000).digits, (Digits{_, _, _, _, 5, 0}));
  EXPECT_EQ(display.get_dot_level(0, 3000), 0.0f);
  EXPECT_EQ(display.get_picture(5000).digits, (Digits{1, 2, 3, 5, 0, 1}));

  display.set_date_format(DateFormat::MONTH_FIRST);
  display.set_time(12, 35, 30, 30000);
  EXPECT_EQ(display.get_picture(30000).digits, (Digits{1, 2, 2, 4, 2, 6}));
}

TEST(Date, IsLeftOutWhileItIsUnknown) {
  ClockDisplay display = clock_with_time();
  display.set_extra_face(Face::DATE, true);
  display.set_time(12, 35, 0, 1000);
  EXPECT_EQ(display.get_picture(1000).digits, (Digits{1, 2, 3, 5, 0, 0}));
  display.set_date(24, 12, 2026);
  display.clear(2000);
  display.set_time(12, 36, 0, 3000);
  EXPECT_EQ(display.get_picture(3000).digits, (Digits{1, 2, 3, 6, 0, 0}));
}

TEST(Temperature, IsShownInTheMiddleBeforeThePressure) {
  struct Case {
    TemperatureUnit unit;
    float celsius;
    Digits digits;
  };
  constexpr Digits PRESSURE{_, _, 1, 0, 1, 3};
  for (const Case &c : {Case{TemperatureUnit::CELSIUS, 21.6f, {_, _, 2, 2, _, _}}, Case{TemperatureUnit::CELSIUS, 5.0f, {_, _, 0, 5, _, _}},
                        Case{TemperatureUnit::CELSIUS, -0.4f, {_, _, 0, 0, _, _}}, Case{TemperatureUnit::FAHRENHEIT, 21.6f, {_, _, 7, 1, _, _}},
                        Case{TemperatureUnit::FAHRENHEIT, 40.0f, {_, 1, 0, 4, _, _}}, Case{TemperatureUnit::FAHRENHEIT, -10.0f, {_, _, 1, 4, _, _}},
                        // left out
                        Case{TemperatureUnit::CELSIUS, -3.0f, PRESSURE}, Case{TemperatureUnit::CELSIUS, NAN, PRESSURE}}) {
    ClockDisplay display = clock_with_time();
    display.set_temperature_unit(c.unit);
    display.set_faces_per_turn(2);
    display.set_extra_face(Face::TEMPERATURE, true);
    display.set_extra_face(Face::PRESSURE, true);
    display.set_temperature(c.celsius);
    display.set_pressure(1013.0f);
    display.set_time(12, 35, 0, 1000);
    EXPECT_EQ(display.get_picture(1000).digits, c.digits) << c.celsius;
    EXPECT_EQ(display.get_dot_level(0, 1000), 0.0f);
    if (c.digits != PRESSURE) {
      EXPECT_EQ(display.get_picture(3000).digits, PRESSURE);
    }
  }
}
