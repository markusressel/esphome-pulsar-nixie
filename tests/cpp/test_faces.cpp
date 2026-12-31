#include <gtest/gtest.h>

#include <vector>

#include "clock_display.h"

using namespace esphome::nixie_tubes;

constexpr uint8_t _ = BLANK;
using Dots = std::array<bool, DOT_COUNT>;
constexpr Dots NO_DOTS{false, false}, BOTH_DOTS{true, true};
constexpr uint32_t NOW = 1798000000, HOUR = 3600, DAY = 24 * HOUR;

static FacePicture picture(Face face, const Moment &moment, uint32_t target = 0, uint32_t start = 0) {
  FacePicture out;
  EXPECT_TRUE(get_face(face, moment, target, start, out));
  return out;
}

TEST(Face, DatesThatDontFitGetTheNearestOne) {
  EXPECT_EQ(to_timestamp(NOW), NOW);
  EXPECT_EQ(to_timestamp(-1), 0U);
  EXPECT_EQ(to_timestamp(4733510400), UINT32_MAX);  // 2120
}

TEST(Face, TimeIsNotOne) {
  FacePicture out;
  EXPECT_FALSE(get_face(Face::TIME, {}, 0, 0, out));
}

TEST(Face, CountdownHasAUnitForEveryLength) {
  struct Case {
    uint32_t left;
    Digits digits;
    Dots dots;
  };
  for (const Case &c : {Case{1, {0, 0, 0, 0, 0, 1}, BOTH_DOTS}, Case{8 * HOUR + 62, {0, 8, 0, 1, 0, 2}, BOTH_DOTS},
                        Case{100 * HOUR - 1, {9, 9, 5, 9, 5, 9}, BOTH_DOTS}, Case{100 * HOUR, {0, 4, 0, 4, 0, 0}, BOTH_DOTS},
                        Case{100 * DAY - 1, {9, 9, 2, 3, 5, 9}, BOTH_DOTS}, Case{100 * DAY, {_, _, _, 1, 0, 0}, NO_DOTS},
                        Case{1096 * DAY + 5, {_, _, 1, 0, 9, 6}, NO_DOTS}}) {
    const FacePicture out = picture(Face::COUNTDOWN, {12, 0, 0, 0, NOW}, NOW + c.left);
    EXPECT_EQ(out.digits, c.digits) << c.left;
    EXPECT_EQ(out.dots, c.dots) << c.left;
    EXPECT_TRUE(out.with_effect);
  }
}

TEST(Face, CountdownBlinksForAMinuteAtTheEnd) {
  for (uint32_t second : {0, 59}) {
    const FacePicture on = picture(Face::COUNTDOWN, {0, 0, 0, 499, NOW + second}, NOW);
    EXPECT_EQ(on.digits, all_tubes(0));
    EXPECT_EQ(on.dots, BOTH_DOTS);
    EXPECT_FALSE(on.with_effect);
    EXPECT_TRUE(on.blinking);
    const FacePicture off = picture(Face::COUNTDOWN, {0, 0, 0, 500, NOW + second}, NOW);
    EXPECT_EQ(off.digits, all_tubes(BLANK));
    EXPECT_EQ(off.dots, NO_DOTS);
    EXPECT_TRUE(off.blinking);
  }
  EXPECT_FALSE(picture(Face::COUNTDOWN, {0, 0, 0, 0, NOW - 1}, NOW).blinking);
  FacePicture out;
  EXPECT_FALSE(get_face(Face::COUNTDOWN, {0, 1, 0, 0, NOW + 60}, NOW, 0, out));
  // no target
  EXPECT_FALSE(get_face(Face::COUNTDOWN, {0, 1, 0, 0, NOW}, 0, 0, out));
}

/// The digits with the hundredths, as they are on the tubes
static Digits with_hundredths(const FacePicture &face) {
  Digits digits = face.digits;
  if (face.hundredths) {
    digits[4] = *face.hundredths / 10;
    digits[5] = *face.hundredths % 10;
  }
  return digits;
}

TEST(Face, CountdownEndsWithHundredthsAndCountsUp) {
  const Countdown countdown{NOW, 60, 600};
  struct Case {
    int left;
    uint32_t milliseconds;
    Digits digits;
    bool hundredths;
  };
  for (const Case &c : {Case{61, 999, {0, 0, 0, 1, 0, 1}, false}, Case{60, 0, {0, 0, 5, 9, 9, 9}, true},
                        Case{60, 10, {0, 0, 5, 9, 9, 8}, true}, Case{59, 0, {0, 0, 5, 8, 9, 9}, true}, Case{1, 500, {0, 0, 0, 0, 4, 9}, true},
                        // the next second is late
                        Case{1, 999, {0, 0, 0, 0, 0, 0}, true}, Case{1, 1030, {0, 0, 0, 0, 0, 0}, true},
                        Case{0, 0, {0, 0, 0, 0, 0, 0}, true}, Case{0, 10, {0, 0, 0, 0, 0, 1}, true}, Case{-59, 999, {0, 0, 5, 9, 9, 9}, true},
                        Case{-60, 0, {0, 0, 0, 1, 0, 0}, false}, Case{-599, 999, {0, 0, 0, 9, 5, 9}, false}}) {
    FacePicture out;
    ASSERT_TRUE(get_face(Face::COUNTDOWN, {0, 0, 0, c.milliseconds, NOW - c.left}, countdown, 0, out)) << c.left;
    EXPECT_EQ(with_hundredths(out), c.digits) << c.left << " " << c.milliseconds;
    EXPECT_EQ(out.hundredths.has_value(), c.hundredths);
    EXPECT_EQ(out.dots, BOTH_DOTS);
    EXPECT_TRUE(out.with_effect);
    EXPECT_FALSE(out.blinking);
  }
  FacePicture out;
  EXPECT_FALSE(get_face(Face::COUNTDOWN, {0, 0, 0, 0, NOW + 600}, countdown, 0, out));
  // the longest one
  ASSERT_TRUE(get_face(Face::COUNTDOWN, {0, 0, 0, 0, NOW - 3600}, {NOW, 3600, 0}, 0, out));
  EXPECT_EQ(with_hundredths(out), (Digits{5, 9, 5, 9, 9, 9}));
}

TEST(Face, CountUpHasTheUnitsOfTheCountdown) {
  struct Case {
    uint32_t since;
    Digits digits;
    Dots dots;
  };
  for (const Case &c : {Case{0, all_tubes(0), BOTH_DOTS}, Case{8 * HOUR + 62, {0, 8, 0, 1, 0, 2}, BOTH_DOTS},
                        Case{100 * HOUR - 1, {9, 9, 5, 9, 5, 9}, BOTH_DOTS}, Case{100 * HOUR, {0, 4, 0, 4, 0, 0}, BOTH_DOTS},
                        Case{100 * DAY - 1, {9, 9, 2, 3, 5, 9}, BOTH_DOTS}, Case{100 * DAY, {_, _, _, 1, 0, 0}, NO_DOTS},
                        Case{NOW - 1, {_, 2, 0, 8, 1, 0}, NO_DOTS}}) {
    const FacePicture out = picture(Face::COUNT_UP, {12, 0, 0, 0, NOW}, 0, NOW - c.since);
    EXPECT_EQ(out.digits, c.digits) << c.since;
    EXPECT_EQ(out.dots, c.dots) << c.since;
    EXPECT_TRUE(out.with_effect);
  }
}

TEST(Face, CountUpNeedsAStartInThePast) {
  FacePicture out;
  EXPECT_FALSE(get_face(Face::COUNT_UP, {12, 0, 0, 0, NOW}, 0, NOW + 1, out));
  EXPECT_FALSE(get_face(Face::COUNT_UP, {12, 0, 0, 0, NOW}, 0, 0, out));
}

TEST(Face, PercentOfTheDay) {
  EXPECT_EQ(picture(Face::PERCENT, {0, 0, 0, 0, 0}).digits, all_tubes(0));
  EXPECT_EQ(picture(Face::PERCENT, {18, 0, 0, 0, 0}).digits, (Digits{7, 5, 0, 0, 0, 0}));
  EXPECT_EQ(picture(Face::PERCENT, {18, 0, 0, 87, 0}).digits, (Digits{7, 5, 0, 0, 0, 1}));
  // a late second doesn't run over
  EXPECT_EQ(picture(Face::PERCENT, {23, 59, 59, 1100, 0}).digits, all_tubes(9));
  EXPECT_EQ(picture(Face::PERCENT, {18, 0, 0, 0, 0}).dots, BOTH_DOTS);
}

TEST(Face, SecondsLeftAndUnixTime) {
  EXPECT_EQ(picture(Face::SECONDS_LEFT, {0, 0, 0, 0, 0}).digits, (Digits{_, 8, 6, 4, 0, 0}));
  EXPECT_EQ(picture(Face::SECONDS_LEFT, {23, 59, 59, 0, 0}).digits, (Digits{_, _, _, _, _, 1}));
  EXPECT_EQ(picture(Face::UNIX, {0, 0, 0, 0, 1798001234}).digits, (Digits{0, 0, 1, 2, 3, 4}));
  EXPECT_EQ(picture(Face::UNIX, {0, 0, 0, 0, 1798001234}).dots, NO_DOTS);
}

TEST(Face, BinaryTakesTurns) {
  const FacePicture hours = picture(Face::BINARY, {18, 59, 30, 0, 0}), minutes = picture(Face::BINARY, {18, 59, 33, 0, 0}),
                    seconds = picture(Face::BINARY, {18, 59, 34, 0, 0});
  EXPECT_EQ(hours.digits, (Digits{0, 1, 0, 0, 1, 0}));
  EXPECT_EQ(hours.dots, (Dots{true, false}));
  EXPECT_EQ(minutes.digits, (Digits{1, 1, 1, 0, 1, 1}));
  EXPECT_EQ(minutes.dots, BOTH_DOTS);
  EXPECT_EQ(seconds.digits, (Digits{1, 0, 0, 0, 1, 0}));
  EXPECT_EQ(seconds.dots, (Dots{false, true}));
}

TEST(Face, NumberFillsUpWithZerosAfterADot) {
  struct Case {
    uint32_t value;
    Dots dots;
    Digits digits;
  };
  for (const Case &c : {Case{0, NO_DOTS, {_, _, _, _, _, 0}}, Case{42, NO_DOTS, {_, _, _, _, 4, 2}},
                        Case{999999, NO_DOTS, all_tubes(9)}, Case{5, {false, true}, {_, _, _, 0, 0, 5}},
                        Case{2150, {false, true}, {_, _, 2, 1, 5, 0}}, Case{5, {true, false}, {_, 0, 0, 0, 0, 5}},
                        Case{5, BOTH_DOTS, {_, 0, 0, 0, 0, 5}}, Case{123456, BOTH_DOTS, {1, 2, 3, 4, 5, 6}}}) {
    const FacePicture out = picture(Face::NUMBER, {12, 0, 0, 0, NOW, {}, {c.value, c.dots}});
    EXPECT_EQ(out.digits, c.digits) << c.value;
    EXPECT_EQ(out.dots, c.dots) << c.value;
    EXPECT_TRUE(out.with_effect);
  }
}

static ClockDisplay awake_display() {
  ClockDisplay display;
  display.set_brightness(1.0f);
  display.set_awake(true, 0U - 1500);
  display.get_picture(0);
  return display;
}

TEST(ShowFace, ReplacesTheTime) {
  ClockDisplay display = awake_display();
  display.set_face(Face::UNIX, 0);
  // dark without the time
  EXPECT_EQ(display.get_picture(0).digits, all_tubes(BLANK));
  // 12 hours only change the normal time
  display.set_twelve_hours(true);
  display.set_time(18, 0, 0, 1000, NOW + 7);
  EXPECT_EQ(display.get_picture(1000).digits, (Digits{0, 0, 0, 0, 0, 7}));
  EXPECT_EQ(display.get_dot_level(0, 1000), 0.0f);
  display.set_face(Face::PERCENT, 0);
  EXPECT_EQ(display.get_picture(1100).digits, (Digits{7, 5, 0, 0, 0, 1}));
  EXPECT_EQ(display.get_dot_level(0, 1100), 1.0f);

  display.set_face(Face::TIME, 0);
  display.set_time(18, 0, 1, 2000, NOW + 8);
  EXPECT_EQ(display.get_picture(2000).digits, (Digits{BLANK, 6, 0, 0, 0, 1}));
}

TEST(ShowFace, OnlyUsesTheDigitEffectWhenItFits) {
  ClockDisplay display = awake_display();
  display.set_digit_effect(Effect::FLIP_ALL);
  display.set_face(Face::PERCENT, 0);
  display.set_time(18, 0, 0, 1000);
  EXPECT_EQ(display.get_picture(1100).digits, (Digits{7, 5, 0, 0, 0, 1}));
  display.set_face(Face::UNIX, 0);
  display.set_time(18, 0, 1, 2000, NOW + 1);
  display.get_picture(2000);
  // only the digits that change
  EXPECT_EQ(display.get_picture(2060).digits, (Digits{1, 1, 0, 0, 0, 1}));
  EXPECT_TRUE(display.is_animating());
}

TEST(ShowFace, KeepsTheEffectOfTheWholeDisplay) {
  ClockDisplay display = awake_display();
  display.set_face(Face::PERCENT, 0);
  display.set_display_effect(Effect::FLIP_ALL);
  display.set_time(18, 0, 29, 1000);
  display.get_picture(1000);
  display.set_time(18, 0, 30, 2000);
  // the face goes on, but doesn't interrupt it
  for (uint32_t t = 0; t < 500; t += 50)
    EXPECT_EQ(display.get_picture(2000 + t).digits, all_tubes(t / 50));
  display.get_picture(2500);
  EXPECT_EQ(display.get_picture(2520).digits, picture(Face::PERCENT, {18, 0, 30, 520, 0}).digits);
}

TEST(ShowFace, TheTimeComesBackAfterTheCountdown) {
  ClockDisplay display = awake_display();
  display.set_face(Face::COUNTDOWN, 0);
  display.set_countdown_target(NOW);
  display.set_time(11, 59, 58, 1000, NOW - 2);
  EXPECT_EQ(display.get_picture(1000).digits, (Digits{0, 0, 0, 0, 0, 2}));
  display.set_time(12, 0, 59, 2000, NOW + 59);
  EXPECT_EQ(display.get_picture(2000).digits, all_tubes(0));
  EXPECT_EQ(display.get_picture(2600).digits, all_tubes(BLANK));
  display.set_time(12, 1, 0, 3000, NOW + 60);
  EXPECT_EQ(display.get_picture(3000).digits, (Digits{1, 2, 0, 1, 0, 0}));
}

TEST(ShowFace, TheTimeIsShownUntilTheCountUpStarts) {
  ClockDisplay display = awake_display();
  display.set_face(Face::COUNT_UP, 0);
  display.set_count_up_start(NOW);
  display.set_time(11, 59, 59, 1000, NOW - 1);
  EXPECT_EQ(display.get_picture(1000).digits, (Digits{1, 1, 5, 9, 5, 9}));
  display.set_time(12, 0, 1, 3000, NOW + 1);
  EXPECT_EQ(display.get_picture(3000).digits, (Digits{0, 0, 0, 0, 0, 1}));
}

TEST(ShowFace, ANewNumberComesWithTheWholeDigitEffectAtAnyTime) {
  // 0.6 s for six digits, which is too long for a digit that changes late in its second
  for (const uint32_t change : {1100, 1600, 1990}) {
    ClockDisplay display = awake_display();
    display.set_face(Face::NUMBER, 0);
    display.set_number(111111);
    display.set_time(12, 0, 0, 1000);
    uint32_t now = 1000;
    auto run_to = [&](uint32_t end) {
      for (; now < end; now += 10) {
        display.set_time(12, 0, now / 1000 - 1, now);
        display.get_picture(now);
      }
      return display.get_picture(end).digits;
    };
    EXPECT_EQ(run_to(change), all_tubes(1));
    display.set_digit_effect(Effect::FLIP_SEQUENCE);
    EXPECT_FALSE(display.is_animating());
    display.set_number(222222);
    display.get_picture(change);
    EXPECT_TRUE(display.is_animating());
    // the first tube is done, the last one hasn't started
    const Digits half = run_to(change + 300);
    EXPECT_EQ(half[0], 2);
    EXPECT_EQ(half[5], 1);
    EXPECT_EQ(run_to(change + 650), all_tubes(2));
    EXPECT_FALSE(display.is_animating());
    // nothing moves with the next seconds
    EXPECT_EQ(run_to(change + 3000), all_tubes(2));
    EXPECT_FALSE(display.is_animating());
  }
}

TEST(ShowFace, IsAlsoAValue) {
  ClockDisplay display = awake_display();
  display.set_extra_face(Face::HUMIDITY, true);
  display.set_humidity(34);
  display.set_extra_face(Face::BINARY, true);
  display.set_faces_per_turn(2);
  auto tick = [&display](uint8_t second) {
    const uint32_t now = 1000 * second;
    display.set_time(12, 5, second, now);
    return display.get_picture(now).digits;
  };
  EXPECT_EQ(tick(29), (Digits{1, 2, 0, 5, 2, 9}));
  EXPECT_EQ(tick(30), number_digits(34, 2));
  // for 6 s, and it goes on meanwhile
  EXPECT_EQ(tick(32), (Digits{0, 0, 0, 1, 0, 1}));
  EXPECT_EQ(display.get_dot_level(1, 32000), 1.0f);
  EXPECT_EQ(tick(34), (Digits{1, 0, 0, 0, 1, 0}));
  EXPECT_EQ(tick(36), (Digits{0, 0, 1, 1, 0, 0}));
  EXPECT_EQ(display.get_picture(37999).digits, (Digits{0, 0, 1, 1, 0, 0}));
  tick(38);
  EXPECT_EQ(display.get_picture(38000).digits, (Digits{1, 2, 0, 5, 3, 8}));
  // back to the face instead of the time
  display.set_extra_face(Face::BINARY, false);
  display.set_face(Face::SECONDS_LEFT, 0);
  display.set_time(12, 6, 30, 90000);
  EXPECT_EQ(display.get_picture(92000).digits, number_digits(86400 - 12 * 3600 - 6 * 60 - 30, 1));
}

/// The digits in the middle of what comes in each of the next `turns` minutes, and how long it stays in seconds
static std::vector<std::pair<Digits, uint32_t>> get_turns(ClockDisplay &display, uint32_t &minute, uint32_t turns) {
  std::vector<std::pair<Digits, uint32_t>> out;
  for (const uint32_t end = minute + turns; minute < end; minute++) {
    out.emplace_back(all_tubes(BLANK), 0);
    for (uint32_t second = 0; second < 60; second++) {
      const uint32_t now = (minute * 60 + second) * 1000;
      display.set_time(12, minute, second, now, NOW + minute * 60 + second);
      const Digits digits = display.get_picture(now + 100).digits;
      display.get_picture(now + 990);
      if (second >= 30 && digits != digit_pairs(12, minute, second) && digits != number_digits(77, 1)) {
        out.back().second++;
        if (second == 31)
          out.back().first = digits;
      }
    }
  }
  return out;
}

TEST(ShowFace, TheExtraFacesTakeTurns) {
  ClockDisplay display = awake_display();
  // every minute
  display.set_display_interval(1);
  uint32_t minute = 1;
  using Turns = std::vector<std::pair<Digits, uint32_t>>;
  const auto left = [](uint32_t at) { return number_digits(43200 - at * 60 - 31, 1); };
  const Digits number = number_digits(42, 1);
  EXPECT_EQ(get_turns(display, minute, 1), (Turns{{all_tubes(BLANK), 0}}));

  display.set_number(42);
  display.set_extra_face(Face::NUMBER, true);
  display.set_extra_face(Face::SECONDS_LEFT, true);
  // over, and not started yet: they have no turn
  display.set_extra_face(Face::COUNTDOWN, true);
  display.set_countdown_target(NOW - 1000);
  display.set_extra_face(Face::COUNT_UP, true);
  display.set_count_up_start(NOW + 100000);
  EXPECT_EQ(get_turns(display, minute, 3), (Turns{{left(2), 6}, {number, 6}, {left(4), 6}}));

  // one that is there all the time has no turn either
  display.set_extra_face_duration(Face::NUMBER, 10);
  display.set_extra_face_duration(Face::SECONDS_LEFT, 10);
  display.set_face(Face::NUMBER, minute * 60000);
  display.set_number(77);
  EXPECT_EQ(get_turns(display, minute, 2), (Turns{{left(5), 10}, {left(6), 10}}));

  // only one is left
  display.set_face(Face::TIME, minute * 60000);
  display.set_number(42);
  display.set_extra_face(Face::SECONDS_LEFT, false);
  EXPECT_EQ(get_turns(display, minute, 2), (Turns{{number, 10}, {number, 10}}));
}

TEST(ShowFace, SeveralOfThemCanComeInOneTurn) {
  // what is on the tubes in each second from :30 on, until the time is back
  auto get_turn = [](ClockDisplay &display, uint8_t minute) {
    std::vector<std::pair<Digits, uint32_t>> out;
    for (uint32_t second = 29; second < 60; second++) {
      const uint32_t now = (minute * 60 + second) * 1000;
      display.set_time(12, minute, second, now);
      const Digits digits = display.get_picture(now).digits;
      if (digits == digit_pairs(12, minute, second))
        continue;
      if (out.empty() || out.back().first != digits)
        out.emplace_back(digits, 0);
      out.back().second++;
    }
    return out;
  };
  using Turn = std::vector<std::pair<Digits, uint32_t>>;
  const Digits date{2, 4, 1, 2, 2, 6}, temperature{_, _, 2, 1, _, _}, humidity = number_digits(34, 2), number = number_digits(7, 1);
  ClockDisplay display = awake_display();
  display.set_display_interval(1);
  display.set_date(24, 12, 2026);
  display.set_temperature(21);
  display.set_humidity(34);
  display.set_number(7);
  for (const Face face : {Face::NUMBER, Face::HUMIDITY, Face::TEMPERATURE, Face::DATE})
    display.set_extra_face(face, true);
  display.set_extra_face_duration(Face::TEMPERATURE, 4);
  display.set_faces_per_turn(3);
  EXPECT_EQ(get_turn(display, 1), (Turn{{date, 2}, {temperature, 4}, {humidity, 2}}));
  // it goes on where it was
  EXPECT_EQ(get_turn(display, 2), (Turn{{number, 6}, {date, 2}, {temperature, 4}}));
  // never one of them twice
  display.set_faces_per_turn(12);
  EXPECT_EQ(get_turn(display, 3), (Turn{{humidity, 2}, {number, 6}, {date, 2}, {temperature, 4}}));
  // one that got lost is left out
  display.set_temperature(NAN);
  EXPECT_EQ(get_turn(display, 4), (Turn{{humidity, 2}, {number, 6}, {date, 2}}));

  // it doesn't start from the front if all others get lost during a turn
  display.set_extra_face(Face::NUMBER, false);
  display.set_extra_face(Face::DATE, false);
  display.set_time(12, 4, 59, 299000);
  display.set_time(12, 5, 0, 300000);
  EXPECT_EQ(display.get_picture(300000).digits, (Digits{1, 2, 0, 5, 0, 0}));
  display.set_time(12, 5, 30, 330000);
  EXPECT_EQ(display.get_picture(330000).digits, humidity);
  display.set_humidity(NAN);
  EXPECT_EQ(display.get_picture(332000).digits, (Digits{1, 2, 0, 5, 3, 0}));

  // a text ends the turn
  display.set_extra_face(Face::DATE, true);
  display.set_humidity(34);
  display.set_time(12, 6, 29, 389000);
  display.set_time(12, 6, 30, 390000);
  EXPECT_EQ(display.get_picture(390000).digits, date);
  display.show_text("1", 1000, 390500);
  EXPECT_EQ(display.get_picture(391500).digits, (Digits{1, 2, 0, 6, 3, 0}));
}

TEST(ShowFace, TheMeasuredValuesCanStayAllTheTime) {
  ClockDisplay display = awake_display();
  display.set_face(Face::TEMPERATURE, 0);
  // the time as long as it is unknown
  display.set_time(12, 0, 0, 1000);
  EXPECT_EQ(display.get_picture(1000).digits, (Digits{1, 2, 0, 0, 0, 0}));
  display.set_temperature(21);
  EXPECT_EQ(display.get_picture(1100).digits, (Digits{_, _, 2, 1, _, _}));
  // and a new one at any time
  display.set_temperature(22);
  EXPECT_EQ(display.get_picture(1200).digits, (Digits{_, _, 2, 2, _, _}));
  EXPECT_EQ(display.get_dot_level(0, 1200), 0.0f);
  // dark without the time, like the other faces, also after a text
  display.clear(2000);
  EXPECT_EQ(display.get_picture(2000).digits, all_tubes(BLANK));
  display.show_text("1", 1000, 3000);
  EXPECT_EQ(display.get_picture(4000).digits, all_tubes(BLANK));

  display.set_date(24, 12, 2026);
  display.set_face(Face::DATE, 5000);
  display.set_time(12, 0, 5, 5000);
  EXPECT_EQ(display.get_picture(5000).digits, (Digits{2, 4, 1, 2, 2, 6}));
  EXPECT_EQ(display.get_dot_level(0, 5000), 1.0f);
}

TEST(ShowFace, TheTimerAndATextGoFirst) {
  ClockDisplay display = awake_display();
  display.set_face(Face::SECONDS_LEFT, 0);
  display.set_time(12, 0, 0, 1000);
  EXPECT_EQ(display.get_picture(1000).digits, number_digits(43200, 1));
  display.start_timer(60, 1000);
  EXPECT_EQ(display.get_picture(1000).digits, (Digits{0, 0, 0, 1, 0, 0}));
  display.stop_timer(1500);
  EXPECT_EQ(display.get_picture(1500).digits, number_digits(43200, 1));
  display.show_text("42", 0, 1600);
  EXPECT_EQ(display.get_picture(1600).digits, number_digits(42, 2));
}
