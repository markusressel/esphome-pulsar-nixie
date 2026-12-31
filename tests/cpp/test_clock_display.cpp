#include <gtest/gtest.h>
#include <vector>

#include "clock_display.h"

using namespace esphome::nixie_tubes;

constexpr LitTimes all_lit(uint16_t lit_us) { return {lit_us, lit_us, lit_us, lit_us, lit_us, lit_us}; }

/// The full brightness in the middle of a fade
constexpr uint16_t HALF_FADED = 344;

/// Switched on, after the animation
ClockDisplay awake_display() {
  ClockDisplay display;
  display.set_awake(true, 0U - 1500);
  display.get_picture(0);
  return display;
}

TEST(ClockDisplay, IsDarkAtFirst) {
  ClockDisplay display;
  const Picture picture = display.get_picture(0);
  EXPECT_EQ(picture.digits, all_tubes(BLANK));
  EXPECT_EQ(picture.lit_us, all_lit(0));
  EXPECT_EQ(picture.only_tube, TUBE_COUNT);
  EXPECT_EQ(display.get_dot_level(0, 3000), 0.0f);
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
  EXPECT_EQ(display.get_dot_level(0, 3000), 0.0f);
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
  EXPECT_FLOAT_EQ(display.get_dot_level(0, 3000), 0.55f);
  display.set_dots_scale(0.5f);
  EXPECT_FLOAT_EQ(display.get_dot_level(0, 3000), 0.275f);
  display.set_time(12, 0, 3, 1000);
  EXPECT_EQ(display.get_dot_level(0, 3000), 0.0f);
  display.set_time(12, 0, 4, 2000);
  display.set_brightness(0.0f);
  EXPECT_EQ(display.get_dot_level(0, 3000), 0.0f);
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

TEST(ClockDisplay, StartsAnEffectOnlyOncePerSecond) {
  ClockDisplay display = awake_display();
  display.set_time(12, 0, 1, 0);
  display.set_digit_effect(Effect::FLIP_ALL);
  display.set_time(12, 0, 2, 1000);
  display.set_time(12, 0, 2, 1300);
  EXPECT_EQ(display.get_picture(1360).digits, (Digits{1, 2, 0, 0, 0, 7}));
}

/// Shows the pictures from `from` to `to`, like the clock does
static Digits run(ClockDisplay &display, uint32_t from, uint32_t to) {
  Digits digits{};
  for (uint32_t now = from; now <= to; now += 10)
    digits = display.get_picture(now).digits;
  return digits;
}

TEST(ClockDisplay, TheEffectEndsWhenTheSecondChanges) {
  struct Case {
    Effect effect;
    uint16_t speed;
    uint32_t start;  // in the second before 13:00:00
  };
  // 12:59:59 to 13:00:00 changes five digits
  for (const Case &c : {Case{Effect::FLIP_ALL, 100, 500}, Case{Effect::FLIP_SEQUENCE, 100, 500}, Case{Effect::FLIP_SEQUENCE, 200, 750},
                        Case{Effect::FADE, 100, 600}, Case{Effect::CROSSFADE, 100, 600}, Case{Effect::FLIP_ALL, 50, 0},
                        Case{Effect::FLIP_STAGGERED, 100, 480}}) {
    ClockDisplay display = awake_display();
    display.set_effect_speed(c.speed);
    display.set_time(12, 59, 59, 1000);
    display.set_digit_effect(c.effect);
    if (c.start > 0) {
      EXPECT_EQ(run(display, 1000, 1000 + c.start - 10), (Digits{1, 2, 5, 9, 5, 9})) << c.start;
      EXPECT_FALSE(display.is_animating());
    }
    run(display, 1000 + c.start, 1990);
    EXPECT_TRUE(display.is_animating());
    display.set_time(13, 0, 0, 2000);
    EXPECT_EQ(display.get_picture(2000).digits, (Digits{1, 3, 0, 0, 0, 0}));
    EXPECT_FALSE(display.is_animating());
  }
}

TEST(ClockDisplay, TheEffectOfOneDigitInSequenceIsShort) {
  ClockDisplay display = awake_display();
  display.set_digit_effect(Effect::FLIP_SEQUENCE);
  display.set_time(23, 59, 58, 1000);
  run(display, 1000, 1890);
  EXPECT_FALSE(display.is_animating());
  EXPECT_EQ(run(display, 1900, 1950), (Digits{2, 3, 5, 9, 5, 5}));
  // a second that comes early or late changes nothing
  display.set_time(23, 59, 59, 1980);
  EXPECT_EQ(run(display, 1980, 2000), (Digits{2, 3, 5, 9, 5, 9}));
  // over midnight
  EXPECT_EQ(run(display, 2010, 3010), all_tubes(0));
  EXPECT_FALSE(display.is_animating());
  display.set_time(0, 0, 0, 3020);
  EXPECT_EQ(display.get_picture(3020).digits, all_tubes(0));
  EXPECT_FALSE(display.is_animating());
}

TEST(ClockDisplay, AWrongGuessOfTheNextSecondIsCorrected) {
  ClockDisplay display = awake_display();
  display.set_digit_effect(Effect::FLIP_ALL);
  // summer time starts
  display.set_time(1, 59, 59, 1000);
  run(display, 1000, 1990);
  display.set_time(3, 0, 0, 2000);
  EXPECT_EQ(run(display, 2000, 2490), (Digits{0, 9, 0, 0, 0, 0}));
  EXPECT_EQ(display.get_picture(2500).digits, (Digits{0, 3, 0, 0, 0, 0}));
}

TEST(ClockDisplay, TheEffectComesAfterTheChangeIfItCannotComeBefore) {
  enum { TOO_LONG, TOO_LATE, STILL_BUSY };
  for (int reason : {TOO_LONG, TOO_LATE, STILL_BUSY}) {
    ClockDisplay display = awake_display();
    display.set_time(12, 0, 1, 1000);
    display.get_picture(1000);
    display.set_digit_effect(Effect::FLIP_ALL);
    if (reason == TOO_LONG)
      display.set_effect_speed(49);
    if (reason == STILL_BUSY) {
      display.set_display_effect(Effect::FLIP_SEQUENCE);
      display.show_text("42", 0, 1100);
      display.show_text("", 0, 1200);
    }
    run(display, reason == TOO_LATE ? 1600 : 1200, 1990);
    EXPECT_FALSE(display.is_animating()) << reason;
    EXPECT_EQ(display.get_picture(1990).digits, (Digits{1, 2, 0, 0, 0, 1})) << reason;
    display.set_time(12, 0, 2, 2000);
    display.get_picture(2000);
    EXPECT_TRUE(display.is_animating()) << reason;
  }
}

TEST(ClockDisplay, ALateEffectDoesNotDelayAllLaterOnes) {
  ClockDisplay display = awake_display();
  display.set_time(12, 0, 1, 1000);
  display.get_picture(1000);
  display.set_digit_effect(Effect::FLIP_ALL);
  display.set_effect_speed(80);  // 625 ms
  // too late for this second: the digit changes without the effect
  display.set_time(12, 0, 2, 2000);
  EXPECT_EQ(display.get_picture(2000).digits, (Digits{1, 2, 0, 0, 0, 2}));
  EXPECT_FALSE(display.is_animating());
  run(display, 2010, 2990);
  EXPECT_TRUE(display.is_animating());
  display.set_time(12, 0, 3, 3000);
  EXPECT_EQ(display.get_picture(3000).digits, (Digits{1, 2, 0, 0, 0, 3}));
  EXPECT_FALSE(display.is_animating());
}

TEST(ClockDisplay, NothingIsAheadIfNoDigitChangesWithTheSecond) {
  enum { TEXT, WHOLE_DISPLAY, WITHOUT_SECONDS, FAST_FACE };
  for (int shown : {TEXT, WHOLE_DISPLAY, WITHOUT_SECONDS, FAST_FACE}) {
    ClockDisplay display = awake_display();
    display.set_digit_effect(Effect::FLIP_ALL);
    display.set_show_seconds(shown != WITHOUT_SECONDS);
    if (shown == WHOLE_DISPLAY) {
      // the humidity comes instead of the next second
      display.set_display_effect(Effect::SHIFT_LEFT);
      display.set_extra_face(Face::HUMIDITY, true);
      display.set_humidity(34);
    }
    if (shown == FAST_FACE)
      display.set_face(Face::PERCENT, 0);
    display.set_time(12, 0, 29, 1000);
    if (shown == TEXT)
      display.show_text("42", 0, 1000);
    run(display, 1000, 1990);
    EXPECT_FALSE(display.is_animating()) << shown;
  }
}

TEST(ClockDisplay, AFaceIsAheadOfTheSecondToo) {
  ClockDisplay display = awake_display();
  display.set_digit_effect(Effect::FLIP_SEQUENCE);
  display.set_face(Face::UNIX, 0);
  display.set_time(23, 59, 59, 1000, 1798000019);
  // two digits change
  EXPECT_EQ(run(display, 1000, 1790), (Digits{0, 0, 0, 0, 1, 9}));
  EXPECT_EQ(run(display, 1800, 1850), (Digits{0, 0, 0, 0, 5, 9}));
  EXPECT_EQ(run(display, 1860, 2000), (Digits{0, 0, 0, 0, 2, 0}));
  EXPECT_FALSE(display.is_animating());
  // the next second is late: no way back to the old digits
  EXPECT_EQ(run(display, 2010, 2050), (Digits{0, 0, 0, 0, 2, 0}));
  display.set_time(0, 0, 0, 2060, 1798000020);
  EXPECT_EQ(run(display, 2060, 2100), (Digits{0, 0, 0, 0, 2, 0}));
  EXPECT_FALSE(display.is_animating());
  // the last second of a countdown: the time is next
  display.set_face(Face::COUNTDOWN, 0);
  display.set_countdown_target(1798000021 - 60);
  EXPECT_EQ(run(display, 2110, 3050), (Digits{BLANK, BLANK, BLANK, BLANK, BLANK, BLANK}));
}

TEST(ClockDisplay, AFaceAmongTheValuesIsAheadOfTheSecondToo) {
  ClockDisplay display = awake_display();
  display.set_digit_effect(Effect::FLIP_ALL);
  display.set_time(12, 0, 0, 1000, 1798000007);
  display.get_picture(1000);
  ASSERT_TRUE(display.show_values("unix_time", 5000, 1000));
  EXPECT_EQ(run(display, 1000, 1490), number_digits(7, 6));
  EXPECT_EQ(run(display, 1500, 1610), number_digits(2, 6));
  EXPECT_EQ(run(display, 1620, 2000), number_digits(8, 6));
}

TEST(ClockDisplay, AFaceThatEndsGivesWayToTheTime) {
  ClockDisplay display = awake_display();
  display.set_digit_effect(Effect::FLIP_ALL);
  display.set_face(Face::COUNT_UP, 0);
  display.set_count_up_start(100);
  // the time jumps back before the start
  display.set_time(12, 0, 5, 1000, 105);
  run(display, 1000, 1990);
  display.set_time(11, 59, 0, 2000, 40);
  EXPECT_EQ(run(display, 2000, 2490), (Digits{9, 9, 9, 9, 0, 9}));
  EXPECT_EQ(display.get_picture(2500).digits, (Digits{1, 1, 5, 9, 0, 0}));
}

TEST(ClockDisplay, TheEffectOfTheWholeDisplayPlaysToItsEnd) {
  ClockDisplay display = awake_display();
  display.set_display_effect(Effect::SHIFT_LEFT);
  display.set_effect_speed(50);  // 1200 ms
  display.set_time(12, 0, 29, 0);
  run(display, 0, 990);
  display.set_time(12, 0, 30, 1000);
  run(display, 1000, 1990);
  display.set_time(12, 0, 31, 2000);
  EXPECT_EQ(run(display, 2000, 2190), (Digits{BLANK, 1, 2, 0, 0, 3}));
  // then the time catches up
  EXPECT_EQ(run(display, 2200, 2210), (Digits{1, 2, 0, 0, 3, 1}));

  // also when the timer starts
  display.start_timer(60, 3000);
  EXPECT_EQ(run(display, 3000, 4190), (Digits{BLANK, 0, 0, 0, 1, 0}));
  EXPECT_EQ(run(display, 4200, 4210), (Digits{0, 0, 0, 0, 5, 9}));
}

TEST(ClockDisplay, TheDigitsKeepTheirEffectDuringTheOneOfTheWholeDisplay) {
  for (const Face face : {Face::TIME, Face::UNIX}) {
    ClockDisplay display = awake_display();
    display.set_brightness(1.0f);
    display.set_digit_effect(Effect::FADE);
    display.set_display_effect(Effect::SHIFT_LEFT);
    display.set_effect_speed(50);  // 800 and 1200 ms
    display.set_face(face, 0);
    const uint8_t last = face == Face::TIME ? 9 : 2, tens = face == Face::TIME ? 2 : 1;
    display.set_time(12, 0, 29, 1000, face == Face::TIME ? 0 : 12);
    display.get_picture(1000);
    // before the second in which both are due
    EXPECT_EQ(run(display, 1000, 1400)[5], last);
    EXPECT_LT(display.get_picture(1400).lit_us[5], SLOT_US);
    EXPECT_EQ(display.get_picture(1400).digits[4], tens);
    run(display, 1400, 1990);
    display.set_time(12, 0, 30, 2000, 13);
    const uint8_t now = face == Face::TIME ? 0 : 3;
    // the last tube has moved to the left, and changes there
    Picture picture = display.get_picture(2000);
    EXPECT_EQ(picture.digits[5], BLANK);
    EXPECT_EQ(picture.digits[4], now);
    for (uint32_t t = 2000; t <= 2350; t += 10)
      picture = display.get_picture(t);
    EXPECT_EQ(picture.digits[3], now);
    EXPECT_LT(picture.lit_us[3], SLOT_US);
    EXPECT_EQ(picture.lit_us[0], SLOT_US);
    // the next second comes in the middle of the shift
    run(display, 2360, 2990);
    display.set_time(12, 0, 31, 3000, 14);
    EXPECT_EQ(run(display, 3000, 3190)[0], BLANK);
    EXPECT_EQ(run(display, 3200, 3210)[5], now + 1);
  }
}

TEST(ClockDisplay, AnotherFaceComesWithTheDisplayEffect) {
  ClockDisplay display = awake_display();
  display.set_display_effect(Effect::SHIFT_LEFT);
  // not before the time is known
  display.set_face(Face::PERCENT, 0);
  EXPECT_FALSE(display.is_animating());
  display.set_face(Face::TIME, 0);
  display.set_time(12, 34, 56, 0);
  display.get_picture(0);

  display.set_face(Face::SECONDS_LEFT, 100);
  // 41104 seconds
  EXPECT_EQ(display.get_picture(100).digits, (Digits{2, 3, 4, 5, 6, BLANK}));
  EXPECT_EQ(display.get_picture(200).digits, (Digits{3, 4, 5, 6, BLANK, BLANK}));
  EXPECT_EQ(display.get_picture(700).digits, (Digits{BLANK, 4, 1, 1, 0, 4}));
  // the same again changes nothing
  display.set_face(Face::SECONDS_LEFT, 710);
  EXPECT_FALSE(display.is_animating());
  // and back
  display.set_face(Face::TIME, 720);
  EXPECT_EQ(display.get_picture(770).digits, (Digits{4, 1, 1, 0, 4, BLANK}));
  EXPECT_EQ(display.get_picture(1320).digits, (Digits{1, 2, 3, 4, 5, 6}));
}

TEST(ClockDisplay, AnotherFaceDoesntInterruptAValueOrTheTimer) {
  for (const bool timer : {false, true}) {
    ClockDisplay display = awake_display();
    display.set_display_effect(Effect::SHIFT_LEFT);
    display.set_time(12, 34, 56, 0);
    if (timer) {
      display.start_timer(60, 0);
    } else {
      display.show_text("424242", 0, 0);
    }
    const Digits before = display.get_picture(700).digits;
    display.set_face(Face::PERCENT, 710);
    EXPECT_EQ(display.get_picture(720).digits, before);
    EXPECT_FALSE(display.is_animating());
  }
}

TEST(ClockDisplay, AnotherFormatComesWithTheWholeDigitEffect) {
  // also right before the second changes, and while the next one is already on its way
  for (const uint32_t start : {100, 550, 700, 950}) {
    ClockDisplay display = awake_display();
    display.set_brightness(1.0f);
    display.set_time(15, 0, 1, 0);
    display.get_picture(0);
    display.set_digit_effect(Effect::FADE);
    uint32_t t = 0, faded = 0;
    auto run_to = [&](uint32_t end) {
      for (; t < end; t += 10) {
        if (t == start)
          display.set_twelve_hours(true);
        if (t % 1000 == 0 && t > 0)
          display.set_time(15, 0, 1 + t / 1000, t);
        const Picture picture = display.get_picture(t);
        // the tens of the hours
        faded += picture.lit_us[0] < SLOT_US;
        if (picture.lit_us[0] == SLOT_US) {
          EXPECT_EQ(picture.digits[0], faded > 0 ? BLANK : 1) << start << " " << t;
        }
      }
    };
    run_to(1990);
    EXPECT_EQ(display.get_picture(1990).digits, (Digits{BLANK, 3, 0, 0, 0, 3})) << start;
    // 400 ms
    EXPECT_GE(faded, 38) << start;
    EXPECT_LE(faded, 40) << start;
  }
}

TEST(ClockDisplay, AnotherFormatChangesNothingElse) {
  enum { NO_TIME, FACE, TEXT, TIMER, SAME };
  for (int shown : {NO_TIME, FACE, TEXT, TIMER, SAME}) {
    ClockDisplay display = awake_display();
    if (shown != NO_TIME)
      display.set_time(shown == SAME ? 11 : 15, 0, 1, 0, 1798000000);
    if (shown == FACE)
      display.set_face(Face::BINARY, 0);
    if (shown == TEXT)
      display.show_text("42", 0, 0);
    if (shown == TIMER)
      display.start_timer(60, 0);
    const Digits before = display.get_picture(100).digits;
    display.set_digit_effect(Effect::FADE);
    display.set_twelve_hours(true);
    EXPECT_EQ(display.get_picture(110).digits, before) << shown;
    EXPECT_FALSE(display.is_animating()) << shown;
  }
}

TEST(ClockDisplay, TheSecondsComeAndGoAtOnceWithoutADigitEffect) {
  ClockDisplay display = awake_display();
  display.set_time(15, 0, 1, 0);
  display.get_picture(0);
  display.set_show_seconds(false);
  EXPECT_EQ(display.get_picture(100).digits, (Digits{1, 5, 0, 0, BLANK, BLANK}));
  display.set_show_seconds(true);
  EXPECT_EQ(display.get_picture(200).digits, (Digits{1, 5, 0, 0, 0, 1}));
}

TEST(ClockDisplay, TheLeadingZeroOfTheHours) {
  struct Case {
    LeadingZero leading_zero;
    bool twelve_hours;
    uint8_t hour, tens, ones;
  };
  constexpr Case CASES[] = {
      {LeadingZero::AUTOMATIC, false, 9, 0, 9},    {LeadingZero::AUTOMATIC, true, 9, BLANK, 9}, {LeadingZero::AUTOMATIC, true, 21, BLANK, 9},
      {LeadingZero::SHOW, false, 9, 0, 9},         {LeadingZero::SHOW, true, 21, 0, 9},         {LeadingZero::HIDE, false, 9, BLANK, 9},
      {LeadingZero::HIDE, false, 0, BLANK, 0},     {LeadingZero::HIDE, true, 21, BLANK, 9},     {LeadingZero::HIDE, false, 10, 1, 0},
      {LeadingZero::HIDE, false, 20, 2, 0},        {LeadingZero::AUTOMATIC, true, 0, 1, 2},     {LeadingZero::AUTOMATIC, true, 12, 1, 2},
  };
  for (const Case &c : CASES) {
    ClockDisplay display = awake_display();
    display.set_twelve_hours(c.twelve_hours);
    display.set_leading_zero(c.leading_zero);
    display.set_time(c.hour, 5, 7, 0);
    EXPECT_EQ(display.get_picture(100).digits, (Digits{c.tens, c.ones, 0, 5, 0, 7})) << int(c.leading_zero) << " " << int(c.hour);
  }
  // it changes at once, and only in the time
  ClockDisplay display = awake_display();
  display.set_time(9, 5, 7, 0);
  display.get_picture(0);
  display.set_leading_zero(LeadingZero::HIDE);
  EXPECT_EQ(display.get_picture(100).digits, (Digits{BLANK, 9, 0, 5, 0, 7}));
  display.start_timer(5, 200);
  EXPECT_EQ(display.get_picture(200).digits, (Digits{0, 0, 0, 0, 0, 5}));
}

TEST(ClockDisplay, TwoFormatsCanChangeAtOnce) {
  ClockDisplay display = awake_display();
  display.set_time(15, 0, 1, 0);
  display.get_picture(0);
  display.set_twelve_hours(true);
  display.set_show_seconds(false);
  EXPECT_EQ(display.get_picture(100).digits, (Digits{BLANK, 3, 0, 0, BLANK, BLANK}));
}

TEST(ClockDisplay, SomethingElseEndsTheEffectOverTheTime) {
  enum { TEXT, NO_TIME, TIMER };
  for (int next : {TEXT, NO_TIME, TIMER}) {
    ClockDisplay display = awake_display();
    display.set_time(12, 0, 29, 0);
    display.get_picture(0);
    display.set_digit_effect(Effect::FADE);
    display.set_display_effect(Effect::SHIFT_LEFT);
    run(display, 0, 990);
    display.set_time(12, 0, 30, 1000);
    run(display, 1000, 1090);
    EXPECT_EQ(display.get_picture(1100).digits, (Digits{0, 0, 3, 0, BLANK, 1}));
    // the digits themselves stand still
    EXPECT_TRUE(display.is_animating());
    if (next == NO_TIME) {
      display.clear(1100);
      EXPECT_EQ(display.get_picture(1100).digits, all_tubes(BLANK));
      continue;
    }
    if (next == TEXT) {
      display.show_text("424242", 0, 1100);
      EXPECT_EQ(display.get_picture(1650).digits, (Digits{BLANK, 4, 2, 4, 2, 4}));
      EXPECT_EQ(display.get_picture(1700).digits, (Digits{4, 2, 4, 2, 4, 2}));
    } else {
      display.start_timer(60, 1100);
      EXPECT_EQ(display.get_picture(1650).digits, (Digits{BLANK, 0, 0, 0, 1, 0}));
    }
  }
}

TEST(ClockDisplay, ANewDigitGlowsWhenItAppears) {
  ClockDisplay display = awake_display();
  display.set_digit_effect(Effect::GLOW);
  auto change = [&display](float brightness, uint32_t now) {
    display.set_brightness(brightness);
    display.set_time(12, 0, 1, now - 1000);
    for (uint32_t t = now - 1000; t < now; t += 10)
      EXPECT_EQ(display.get_picture(t).digits[5], 1);
    display.set_time(12, 0, 2, now);
    EXPECT_EQ(display.get_picture(now).digits[5], 2);
  };
  // twice as much light for the new digit
  change(0.25f, 1000);  // 325 us
  EXPECT_EQ(display.get_picture(1000).lit_us, (LitTimes{325, 325, 325, 325, 325, 650}));
  EXPECT_EQ(display.get_picture(1200).lit_us, (LitTimes{325, 325, 325, 325, 325, 406}));
  EXPECT_EQ(display.get_picture(1400).lit_us, all_lit(325));
  EXPECT_FALSE(display.is_animating());
  // no brighter than possible, and the others keep their brightness
  change(0.75f, 3000);  // 775 us
  EXPECT_EQ(display.get_picture(3000).lit_us, (LitTimes{775, 775, 775, 775, 775, SLOT_US}));
  EXPECT_EQ(display.get_picture(3400).lit_us, all_lit(775));
  // also with a slow effect
  display.set_effect_speed(50);
  change(0.25f, 5000);
  EXPECT_GT(display.get_picture(5500).lit_us[5], 325);
  // nothing to see with full brightness and in the dark
  change(1.0f, 7000);
  EXPECT_EQ(display.get_picture(7000).lit_us, all_lit(SLOT_US));
  change(0.0f, 9000);
  EXPECT_EQ(display.get_picture(9000).lit_us, all_lit(0));
}

TEST(ClockDisplay, FadesDownToTheChosenPulse) {
  for (const auto [chosen, used] : {std::pair{60, 60}, std::pair{0, 20}, std::pair{500, 100}}) {
    ClockDisplay display = awake_display();
    display.set_fade_minimum(chosen);
    display.set_brightness(1.0f);
    display.set_awake(false, 0);
    EXPECT_EQ(display.get_picture(1499).lit_us[0], used);
  }
}

TEST(ClockDisplay, WakesUpWithAnEvenFade) {
  ClockDisplay display;
  display.set_wake_animation(SwitchAnimation::NONE);
  display.set_time(12, 34, 50, 0);
  display.set_awake(true, 0);
  // the light squares the brightness
  display.set_brightness(0.0f, 1.0f);
  EXPECT_FALSE(display.is_lit(0));
  display.set_brightness(0.000001f, 1.0f);
  EXPECT_EQ(display.get_picture(10).lit_us, all_lit(MIN_FADE_US));
  display.set_brightness(0.25f, 1.0f);
  EXPECT_EQ(display.get_picture(500).lit_us, all_lit(HALF_FADED));
  display.set_brightness(1.0f, 1.0f);
  EXPECT_EQ(display.get_picture(1000).lit_us, all_lit(SLOT_US));
  // later changes don't start in the dark
  display.set_brightness(0.25f, 1.0f);
  EXPECT_EQ(display.get_picture(5000).lit_us, all_lit(325));
}

TEST(ClockDisplay, IsBusyWithWhatARestartWouldLose) {
  ClockDisplay display = awake_display();
  display.set_time(12, 0, 0, 0);
  EXPECT_FALSE(display.is_busy());
  display.start_timer(60, 0);
  EXPECT_TRUE(display.is_busy());
  display.stop_timer(0);
  display.start_protection(0, 0, 60000, 0);
  EXPECT_TRUE(display.is_busy());
  display.stop_protection(0);
  display.show_text("42", 1000, 0);
  EXPECT_TRUE(display.is_busy());
  // it could stay forever
  display.show_text("42", 0, 0);
  EXPECT_FALSE(display.is_busy());
  ASSERT_TRUE(display.show_values("binary", 1000, 0));
  EXPECT_TRUE(display.is_busy());
  display.show_values("", 0, 0);
  EXPECT_FALSE(display.is_busy());
  // the schedule comes back by itself
  display.set_extra_face(Face::HUMIDITY, true);
  display.set_humidity(34);
  display.set_time(12, 0, 30, 30000);
  EXPECT_FALSE(display.is_busy());
}

TEST(ClockDisplay, WorksWhenTheMillisecondsWrapAround) {
  // the wrap-around comes 100, 250, ... ms after the start
  for (uint32_t before : {100, 250, 600, 750, 1300, 2300, 2600}) {
    const uint32_t start = 0U - before;
    ClockDisplay display;
    display.set_brightness(1.0f);
    display.set_awake(true, start - 1500);
    display.get_picture(start);
    display.set_digit_effect(Effect::FLIP_ALL);
    display.set_dots_mode(DotsMode::EVERY_SECOND);
    display.set_dots_duration(300);
    display.set_extra_face(Face::HUMIDITY, true);
    display.set_humidity(34);
    display.set_time(12, 0, 28, start);
    EXPECT_EQ(display.get_dot_level(0, start), 1.0f) << before;
    EXPECT_EQ(display.get_dot_level(0, start + 299), 1.0f) << before;
    EXPECT_EQ(display.get_dot_level(0, start + 300), 0.0f) << before;
    auto at = [&display, start](uint32_t from, uint32_t to) {
      Digits digits{};
      for (uint32_t t = from; t <= to; t += 10)
        digits = display.get_picture(start + t).digits;
      return digits;
    };
    EXPECT_EQ(at(500, 990), (Digits{1, 2, 0, 0, 2, 9})) << before;
    EXPECT_TRUE(display.is_animating()) << before;
    display.set_time(12, 0, 29, start + 1000);
    EXPECT_EQ(at(1000, 1000), (Digits{1, 2, 0, 0, 2, 9})) << before;
    EXPECT_FALSE(display.is_animating()) << before;
    // a value for 2 s
    display.set_time(12, 0, 30, start + 1100);
    EXPECT_EQ(at(1100, 3090), number_digits(34, 2)) << before;
    EXPECT_EQ(at(3100, 3100), (Digits{1, 2, 0, 0, 3, 0})) << before;
    // the zeros of the timer
    display.set_timer_end(1500);
    display.set_timer_blink(false);
    display.start_timer(1, start + 3100);
    EXPECT_TRUE(display.update_timer(start + 4100)) << before;
  }
  for (uint32_t before : {100, 1100, 2400}) {
    const uint32_t start = 0U - before;
    ClockDisplay display;
    display.set_timer_end(1500);
    display.start_timer(1, start);
    EXPECT_FALSE(display.update_timer(start + 999)) << before;
    EXPECT_TRUE(display.update_timer(start + 1000)) << before;
    EXPECT_FALSE(display.update_timer(start + 1010)) << before;
    EXPECT_TRUE(display.is_timer_active()) << before;
    EXPECT_FALSE(display.update_timer(start + 2499)) << before;
    EXPECT_TRUE(display.is_timer_active()) << before;
    display.update_timer(start + 2500);
    EXPECT_FALSE(display.is_timer_active()) << before;
  }
}

TEST(ClockDisplay, TheEffectCanStartABitLate) {
  for (uint32_t late : {99, 100}) {
    ClockDisplay display = awake_display();
    display.set_time(12, 0, 1, 1000);
    display.get_picture(1490);
    display.set_digit_effect(Effect::FLIP_ALL);
    display.get_picture(1500 + late);
    EXPECT_EQ(display.is_animating(), late < 100) << late;
  }
}

TEST(RestartTimeout, WaitsUntilTheClockIsNotBusy) {
  RestartTimeout timeout(600);
  EXPECT_FALSE(timeout.due(false, false, 599));
  EXPECT_TRUE(timeout.due(false, false, 600));
  EXPECT_FALSE(timeout.due(true, false, 1000));
  EXPECT_FALSE(timeout.due(false, false, 1599));
  EXPECT_FALSE(timeout.due(false, true, 1600));
  EXPECT_TRUE(timeout.due(false, false, 1700));
  // over the wrap-around
  EXPECT_FALSE(timeout.due(true, false, 0U - 100));
  EXPECT_FALSE(timeout.due(false, false, 499));
  EXPECT_TRUE(timeout.due(false, false, 500));
}

TEST(HourBeep, DoesNotRepeatAfterARestart) {
  HourBeep beep;
  EXPECT_FALSE(beep.due(12, 0));
  EXPECT_FALSE(beep.due(12, 0));
  EXPECT_TRUE(beep.due(13, 0));
}

TEST(ClockDisplay, MovesTheWholeDisplayAtTheInterval) {
  ClockDisplay display = awake_display();
  display.set_digit_effect(Effect::FLIP_ALL);
  display.set_display_effect(Effect::SHIFT_LEFT);
  display.set_display_interval(1);
  display.set_time(12, 34, 29, 0);
  display.get_picture(900);
  display.set_time(12, 34, 30, 1000);
  EXPECT_EQ(display.get_picture(1000).digits, (Digits{2, 3, 4, 0, 0, BLANK}));
  EXPECT_TRUE(display.is_animating());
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
  EXPECT_EQ(display.get_dot_level(0, 3000), 1.0f);
  display.set_calibrating(false);
  EXPECT_EQ(display.get_picture(0).digits, (Digits{1, 2, 0, 0, 0, 1}));
  EXPECT_EQ(display.get_dot_level(0, 3000), 0.0f);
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
  EXPECT_EQ(display.get_dot_level(0, 3000), 0.0f);

  display.start_protection(4, 6, 60000, 0);
  picture = display.get_picture(3000);
  EXPECT_EQ(picture.digits[4], 6);
  EXPECT_EQ(picture.only_tube, 4);
  EXPECT_TRUE(picture.cleaning);
  display.stop_protection(2000);
  EXPECT_FALSE(display.is_protecting());
  EXPECT_EQ(display.get_picture(3000).only_tube, TUBE_COUNT);
  EXPECT_FALSE(display.get_picture(3000).cleaning);
}

TEST(ClockDisplay, WakesUpAndFallsAsleep) {
  ClockDisplay display;
  const Digits time{1, 2, 3, 4, 5, 0};
  display.set_wake_animation(SwitchAnimation::ONE_BY_ONE);
  display.set_sleep_animation(SwitchAnimation::COUNT);
  display.set_time(12, 34, 50, 0);
  display.set_awake(true, 0);
  display.set_brightness(1.0f);
  EXPECT_EQ(display.get_picture(149).digits, (Digits{1, BLANK, BLANK, BLANK, BLANK, BLANK}));
  EXPECT_TRUE(display.is_animating());
  EXPECT_EQ(display.get_picture(1200).digits, time);
  EXPECT_FALSE(display.is_animating());

  // backwards and with its own fade, whatever the light does meanwhile
  display.set_awake(false, 10000);
  display.set_brightness(0.9f);
  display.set_awake(false, 10100);
  EXPECT_EQ(display.get_picture(10000).digits, time);
  EXPECT_EQ(display.get_picture(10000).lit_us, all_lit(SLOT_US));
  EXPECT_FLOAT_EQ(display.get_dot_level(0, 10000), 1.0f);
  EXPECT_EQ(display.get_picture(10500).digits, time);
  EXPECT_EQ(display.get_picture(10500).lit_us, all_lit(HALF_FADED));
  EXPECT_FLOAT_EQ(display.get_dot_level(0, 10500), 0.344f);
  EXPECT_EQ(display.get_picture(10800).digits, (Digits{1, 2, 2, 2, 2, 0}));
  EXPECT_EQ(display.get_picture(10999).lit_us, all_lit(MIN_FADE_US));
  EXPECT_TRUE(display.is_animating());
  // dark afterwards, also when the light still fades
  EXPECT_EQ(display.get_picture(11000).lit_us, all_lit(0));
  EXPECT_EQ(display.get_dot_level(0, 11000), 0.0f);
  EXPECT_FALSE(display.is_animating());
}

TEST(ClockDisplay, DotsTakePartInTheAnimations) {
  struct Case {
    SwitchAnimation animation;
    uint32_t left, right;  // when the dots appear while waking up
  };
  for (const Case &c : {Case{SwitchAnimation::NONE, 0, 0}, Case{SwitchAnimation::ROLL, 200, 400},
                        Case{SwitchAnimation::ONE_BY_ONE, 300, 750}, Case{SwitchAnimation::CENTER, 300, 300},
                        Case{SwitchAnimation::COUNT, 0, 0}, Case{SwitchAnimation::SLIDE, 600, 300},
                        Case{SwitchAnimation::FLIP_SEQUENCE, 0, 0}, Case{SwitchAnimation::ONE_BY_ONE_FLIP, 200, 500},
                        Case{SwitchAnimation::CENTER_FLIP, 100, 100}, Case{SwitchAnimation::SLOT_MACHINE, 0, 0},
                        Case{SwitchAnimation::FLIP_STAGGERED, 0, 0}}) {
    ClockDisplay display;
    display.set_wake_animation(c.animation);
    display.set_sleep_animation(c.animation);
    // also in a second in which the dots are off
    display.set_time(12, 34, 51, 0);
    display.set_awake(true, 0);
    display.set_brightness(1.0f);
    const uint32_t duration = switch_duration(c.animation);
    for (uint32_t t = 0; t < duration; t += 10) {
      EXPECT_EQ(display.get_dot_level(0, t) > 0, t >= c.left) << static_cast<int>(c.animation) << " at " << t;
      EXPECT_EQ(display.get_dot_level(1, t) > 0, t >= c.right) << static_cast<int>(c.animation) << " at " << t;
    }
    EXPECT_EQ(display.get_dot_level(0, duration), 0.0f);

    // backwards, if they were on
    display.set_time(12, 34, 52, 5000);
    display.set_awake(false, 5000);
    display.set_time(12, 34, 53, 5010);
    for (uint32_t t = 0; t < duration; t += 10) {
      EXPECT_EQ(display.get_dot_level(0, 5000 + t) > 0, duration - t >= c.left) << static_cast<int>(c.animation) << " at " << t;
      EXPECT_EQ(display.get_dot_level(1, 5000 + t) > 0, duration - t >= c.right) << static_cast<int>(c.animation) << " at " << t;
    }
    EXPECT_EQ(display.get_dot_level(0, 5000 + duration), 0.0f);
  }
}

TEST(ClockDisplay, DotsStayOffWhenFallingAsleepWithoutThem) {
  ClockDisplay display = awake_display();
  display.set_brightness(1.0f);
  display.set_time(12, 34, 51, 0);
  display.set_awake(false, 0);
  display.set_time(12, 34, 52, 100);
  EXPECT_EQ(display.get_dot_level(0, 200), 0.0f);
  // but they come back in the middle of it
  display.set_awake(true, 200);
  EXPECT_GT(display.get_dot_level(0, 200), 0.0f);
  display.set_time(12, 34, 53, 250);
  display.set_awake(false, 300);
  EXPECT_GT(display.get_dot_level(0, 300), 0.0f);
}

TEST(ClockDisplay, OnlyGetsDarkerWhileFallingAsleep) {
  for (uint32_t wake_time : {100, 700, 1400, 5000}) {
    ClockDisplay display;
    display.set_time(12, 34, 50, 0);
    display.set_awake(true, 0);
    display.set_brightness(0.8f);
    uint16_t last = display.get_picture(wake_time).lit_us[0];
    display.set_awake(false, wake_time);
    // no jump at the start, also when it was still waking up
    EXPECT_EQ(display.get_picture(wake_time).lit_us[0], last);
    for (uint32_t t = 0; t <= 1500; t += 10) {
      const uint16_t lit = display.get_picture(wake_time + t).lit_us[0];
      EXPECT_LE(lit, last);
      last = lit;
    }
    EXPECT_EQ(last, 0);
  }
}

TEST(ClockDisplay, FadesEachDigitAndDotInTheAnimations) {
  ClockDisplay display;
  display.set_wake_animation(SwitchAnimation::CENTER);
  display.set_sleep_animation(SwitchAnimation::CENTER);
  display.set_wake_fade(false);
  display.set_sleep_fade(false);
  display.set_wake_digit_fade(true);
  display.set_time(12, 34, 50, 0);
  display.set_awake(true, 0);
  display.set_brightness(1.0f);
  // the pair in the center, the dots, the next pair
  EXPECT_EQ(display.get_picture(150).lit_us, (LitTimes{0, 0, HALF_FADED, HALF_FADED, 0, 0}));
  EXPECT_EQ(display.get_picture(450).lit_us, (LitTimes{0, 0, SLOT_US, SLOT_US, 0, 0}));
  EXPECT_FLOAT_EQ(display.get_dot_level(0, 450), 0.25f);
  EXPECT_EQ(display.get_picture(750).lit_us, (LitTimes{0, HALF_FADED, SLOT_US, SLOT_US, HALF_FADED, 0}));
  EXPECT_FLOAT_EQ(display.get_dot_level(1, 750), 1.0f);
  EXPECT_EQ(display.get_picture(1200).lit_us, all_lit(SLOT_US));

  // chosen on its own for falling asleep
  display.set_awake(false, 5000);
  EXPECT_EQ(display.get_picture(5150).lit_us, all_lit(SLOT_US));
  display.set_sleep_digit_fade(true);
  EXPECT_EQ(display.get_picture(5150).lit_us, (LitTimes{HALF_FADED, SLOT_US, SLOT_US, SLOT_US, SLOT_US, HALF_FADED}));
  EXPECT_EQ(display.get_picture(6050).lit_us, (LitTimes{0, 0, HALF_FADED, HALF_FADED, 0, 0}));
}

TEST(ClockDisplay, AnimationsHaveTheirOwnSpeed) {
  constexpr uint8_t _ = BLANK;
  for (const uint32_t percent : {50, 100, 200, 70}) {
    auto real = [percent](uint32_t ms) { return ms * 100 / percent; };
    ClockDisplay display;
    display.set_wake_animation(SwitchAnimation::ONE_BY_ONE);
    display.set_sleep_animation(SwitchAnimation::ONE_BY_ONE);
    display.set_switch_speed(percent);
    display.set_time(12, 34, 50, 0);
    display.set_awake(true, 0);
    display.set_brightness(1.0f);
    EXPECT_EQ(display.get_picture(real(500)).digits, (Digits{1, 2, 3, _, _, _}));
    EXPECT_TRUE(display.is_animating());
    display.get_picture(real(1200));
    EXPECT_FALSE(display.is_animating());
    display.set_awake(false, 10000);
    // complete at the start
    EXPECT_EQ(display.get_picture(10000).digits, (Digits{1, 2, 3, 4, 5, 0}));
    EXPECT_EQ(display.get_picture(10000 + real(700)).digits, (Digits{1, 2, 3, _, _, _}));
    EXPECT_TRUE(display.is_lit(10000 + real(1200) - 1));
    EXPECT_FALSE(display.is_lit(10000 + real(1200)));
  }
}

TEST(ClockDisplay, EffectsHaveTheirOwnSpeed) {
  ClockDisplay display = awake_display();
  display.set_time(12, 0, 1, 0);
  display.set_effect_speed(50);
  display.set_digit_effect(Effect::FLIP_ALL);
  display.get_picture(0);
  EXPECT_EQ(display.get_picture(720).digits, (Digits{1, 2, 0, 0, 0, 7}));
  display.set_time(12, 0, 2, 1000);
  EXPECT_EQ(display.get_picture(1000).digits, (Digits{1, 2, 0, 0, 0, 2}));
  EXPECT_FALSE(display.is_animating());
  // a value stays for 2 s after the effect
  display.set_display_effect(Effect::FLIP_ALL);
  display.set_extra_face(Face::HUMIDITY, true);
  display.set_humidity(34);
  display.set_time(12, 0, 30, 3000);
  EXPECT_EQ(display.get_picture(5999).digits, number_digits(34, 2));
  EXPECT_EQ(display.get_picture(6000).digits, all_tubes(0));
}

TEST(ClockDisplay, WakesUpWithoutAFade) {
  ClockDisplay display;
  display.set_wake_fade(false);
  display.set_time(12, 34, 50, 0);
  display.set_awake(true, 0);
  display.set_brightness(0.01f, 0.5f);
  // only the first tube has appeared
  EXPECT_EQ(display.get_picture(0).lit_us, (LitTimes{550, 0, 0, 0, 0, 0}));
  // the light can take longer than the animation
  display.set_brightness(0.4f, 0.5f);
  EXPECT_EQ(display.get_picture(1600).lit_us, all_lit(550));
  display.set_brightness(0.5f, 0.5f);
  // later changes fade
  display.set_brightness(0.6f, 1.0f);
  EXPECT_EQ(display.get_picture(5000).lit_us, all_lit(640));
}

TEST(ClockDisplay, FallsAsleepWithoutAFade) {
  ClockDisplay display = awake_display();
  display.set_sleep_fade(false);
  display.set_brightness(0.5f);
  display.set_awake(false, 0);
  display.set_brightness(0.1f, 0.0f);
  EXPECT_EQ(display.get_picture(900).lit_us, all_lit(550));
  EXPECT_EQ(display.get_picture(1499).lit_us, (LitTimes{550, 0, 0, 0, 0, 0}));
  EXPECT_EQ(display.get_picture(1500).lit_us, all_lit(0));
}

TEST(ClockDisplay, SwitchesAtOnceWithoutAnimationAndFade) {
  ClockDisplay display;
  display.set_wake_animation(SwitchAnimation::NONE);
  display.set_sleep_animation(SwitchAnimation::NONE);
  display.set_time(12, 34, 50, 0);
  display.set_awake(true, 0);
  display.set_brightness(1.0f);
  // with a fade it takes its time
  EXPECT_EQ(display.get_picture(0).digits, (Digits{1, 2, 3, 4, 5, 0}));
  EXPECT_TRUE(display.is_animating());
  display.set_awake(false, 5000);
  EXPECT_GT(display.get_picture(5900).lit_us[0], 0);

  display.set_wake_fade(false);
  display.set_sleep_fade(false);
  display.set_awake(true, 10000);
  display.set_brightness(0.0f, 1.0f);
  EXPECT_EQ(display.get_picture(10000).lit_us, all_lit(SLOT_US));
  EXPECT_FALSE(display.is_animating());
  display.set_awake(false, 11000);
  EXPECT_EQ(display.get_picture(11000).lit_us, all_lit(0));
}

TEST(ClockDisplay, TurnsAroundInTheMiddleOfTheAnimation) {
  ClockDisplay display = awake_display();
  const Digits time{1, 2, 3, 4, 5, 0};
  display.set_brightness(1.0f);
  display.set_time(12, 34, 50, 0);
  display.set_awake(false, 1000);
  const Digits before = display.get_picture(1750).digits;
  EXPECT_EQ(before, switch_frame(SwitchAnimation::ROLL, time, 750));
  display.set_awake(true, 1750);
  EXPECT_EQ(display.get_picture(1750).digits, before);
  EXPECT_EQ(display.get_picture(2500).digits, time);
}

TEST(ClockDisplay, TheSlotMachineStopsAtTheTimeWhateverEffectIsChosen) {
  for (const Effect effect : {Effect::NONE, Effect::FLIP_ALL, Effect::FLIP_SEQUENCE, Effect::FADE, Effect::GLOW}) {
    for (uint32_t offset = 0; offset < 1000; offset += 50) {
      ClockDisplay display;
      display.set_wake_animation(SwitchAnimation::SLOT_MACHINE);
      display.set_digit_effect(effect);
      // also one of the whole display in the middle of it
      display.set_display_effect(Effect::SHIFT_LEFT);
      display.set_time(12, 34, 28, 0);
      display.set_awake(true, offset);
      display.set_brightness(1.0f);
      uint32_t second = 28;
      uint8_t last = display.get_picture(offset).digits[5];
      for (uint32_t t = 0; t < 1450; t += 10) {
        const uint32_t now = offset + t;
        const bool changed = now / 1000 + 28 != second;
        second = now / 1000 + 28;
        display.set_time(12, 34, second, now);
        const Digits digits = display.get_picture(now).digits;
        const Digits expected = switch_frame(SwitchAnimation::SLOT_MACHINE, digit_pairs(12, 34, second), t);
        ASSERT_EQ(digits, expected) << static_cast<int>(effect) << " from " << offset << " at " << t;
        // one more step when the second changes, never back
        ASSERT_LE((digits[5] + 10 - last) % 10, changed ? 2 : 1);
        last = digits[5];
      }
      // then the clock goes on with its effects, which end with the change of the second
      const uint32_t later = (offset + 1440) / 1000 * 1000 + 2000;
      for (uint32_t now = offset + 1450; now <= later; now += 10) {
        display.set_time(12, 34, now / 1000 + 28, now);
        display.get_picture(now);
      }
      EXPECT_EQ(display.get_picture(later).digits, digit_pairs(12, 34, later / 1000 + 28)) << static_cast<int>(effect) << " from " << offset;
    }
  }
}

TEST(ClockDisplay, TheSlotMachineTurnsAroundInTheMiddle) {
  ClockDisplay display = awake_display();
  display.set_wake_animation(SwitchAnimation::SLOT_MACHINE);
  display.set_sleep_animation(SwitchAnimation::SLOT_MACHINE);
  display.set_brightness(1.0f);
  display.set_time(12, 34, 50, 0);
  display.set_awake(false, 0);
  // the last tube starts first
  EXPECT_EQ(display.get_picture(100).digits, (Digits{1, 2, 3, 4, 5, 9}));
  const Digits before = display.get_picture(700).digits;
  EXPECT_EQ(before, switch_frame(SwitchAnimation::SLOT_MACHINE, {1, 2, 3, 4, 5, 0}, 750));
  display.set_awake(true, 700);
  EXPECT_EQ(display.get_picture(700).digits, before);
  EXPECT_EQ(display.get_picture(1400).digits, (Digits{1, 2, 3, 4, 5, 0}));
}

TEST(ClockDisplay, FlickersDifferentlyEveryTimeButNotWhenItTurnsAround) {
  ClockDisplay display = awake_display();
  display.set_wake_animation(SwitchAnimation::FLICKER);
  display.set_sleep_animation(SwitchAnimation::FLICKER);
  display.set_brightness(1.0f);
  display.set_time(12, 34, 50, 0);
  display.set_awake(false, 0);
  // the lit times of the tubes in the wake animation, every 10 ms
  auto wake = [&display](uint32_t start) {
    display.set_awake(true, start);
    std::vector<decltype(display.get_picture(0).lit_us)> frames;
    for (uint32_t t = 0; t < 1000; t += 10)
      frames.push_back(display.get_picture(start + t).lit_us);
    return frames;
  };
  const auto first = wake(10000);
  display.set_awake(false, 20000);
  EXPECT_NE(wake(30000), first);
  display.set_awake(false, 40000);
  // falling asleep again after 500 ms goes the same way back
  display.set_awake(true, 50000);
  std::vector<Digits> digits;
  for (uint32_t t = 0; t < 500; t += 10)
    digits.push_back(display.get_picture(50000 + t).digits);
  display.set_awake(false, 50500);
  for (uint32_t t = 10; t < 500; t += 10)
    EXPECT_EQ(display.get_picture(50500 + t).digits, digits[(500 - t) / 10]) << t;
}

TEST(ClockDisplay, IsDarkAfterFallingAsleepWithoutAPictureInBetween) {
  ClockDisplay display = awake_display();
  display.set_brightness(1.0f);
  display.set_awake(false, 0);
  EXPECT_TRUE(display.is_lit(1499));
  EXPECT_FALSE(display.is_lit(1500));
  display.start_protection(0, 0, 1000, 1500);
  EXPECT_TRUE(display.is_lit(1500));
}

TEST(ClockDisplay, ShowsPressureAndHumidity) {
  constexpr uint8_t _ = BLANK;
  ClockDisplay display = awake_display();
  display.set_brightness(1.0f);
  display.set_faces_per_turn(2);
  display.set_extra_face(Face::PRESSURE, true);
  display.set_pressure(1013.4f);
  display.set_extra_face(Face::HUMIDITY, true);
  display.set_humidity(34.6f);
  display.set_time(12, 34, 29, 0);
  display.set_time(12, 34, 30, 1000);
  EXPECT_EQ(display.get_picture(1000).digits, (Digits{_, _, 1, 0, 1, 3}));
  // the dots are off, except to calibrate them
  EXPECT_EQ(display.get_dot_level(0, 1000), 0.0f);
  display.set_calibrating(true);
  EXPECT_EQ(display.get_dot_level(0, 1000), 1.0f);
  display.set_calibrating(false);
  // the time goes on meanwhile
  display.set_time(12, 34, 31, 2000);
  EXPECT_EQ(display.get_picture(2999).digits, (Digits{_, _, 1, 0, 1, 3}));
  EXPECT_EQ(display.get_picture(3000).digits, (Digits{_, _, _, _, 3, 5}));
  display.set_time(12, 34, 34, 4999);
  EXPECT_EQ(display.get_picture(4999).digits, (Digits{_, _, _, _, 3, 5}));
  EXPECT_EQ(display.get_picture(5000).digits, (Digits{1, 2, 3, 4, 3, 4}));
  EXPECT_EQ(display.get_dot_level(0, 5000), 1.0f);
}

TEST(ClockDisplay, ShowsValuesWithTheNixieEffect) {
  constexpr uint8_t _ = BLANK;
  ClockDisplay display = awake_display();
  display.set_display_effect(Effect::SHIFT_LEFT);
  display.set_extra_face(Face::HUMIDITY, true);
  display.set_humidity(50.0f);
  display.set_time(12, 34, 29, 0);
  display.get_picture(700);
  display.set_time(12, 34, 30, 1000);
  EXPECT_EQ(display.get_picture(1000).digits, (Digits{2, 3, 4, 2, 9, _}));
  EXPECT_EQ(display.get_picture(1600).digits, (Digits{_, _, _, _, 5, 0}));
  EXPECT_EQ(display.get_picture(3599).digits, (Digits{_, _, _, _, 5, 0}));
  EXPECT_EQ(display.get_picture(3600).digits, (Digits{_, _, _, 5, 0, _}));
  EXPECT_EQ(display.get_picture(4200).digits, (Digits{1, 2, 3, 4, 3, 0}));

  // the time gets lost while a value is shown
  display.set_time(12, 35, 0, 31000);
  EXPECT_EQ(display.get_picture(32000).digits, (Digits{_, _, _, _, 5, 0}));
  display.clear(32000);
  EXPECT_EQ(display.get_picture(32000).digits, all_tubes(BLANK));
  EXPECT_EQ(display.get_picture(40000).digits, all_tubes(BLANK));
}

TEST(ClockDisplay, ConvertsThePressureAndLeavesOutUnknownValues) {
  constexpr uint8_t _ = BLANK;
  auto shown = [](PressureUnit unit, float pressure) {
    ClockDisplay display = awake_display();
    display.set_faces_per_turn(2);
    display.set_extra_face(Face::PRESSURE, true);
    display.set_pressure_unit(unit);
    display.set_pressure(pressure);
    display.set_extra_face(Face::HUMIDITY, true);  // but it is not known
    display.set_time(1, 1, 30, 0);
    return display.get_picture(0).digits;
  };
  const Digits time{0, 1, 0, 1, 3, 0};
  EXPECT_EQ(shown(PressureUnit::MMHG, 1013.25f), (Digits{_, _, _, 7, 6, 0}));
  EXPECT_EQ(shown(PressureUnit::INHG, 1013.25f), (Digits{_, _, _, _, 3, 0}));
  EXPECT_EQ(shown(PressureUnit::MBAR, NAN), time);
}

TEST(Buzzer, IsNeverLouderThanInTheOriginalFirmware) {
  EXPECT_FLOAT_EQ(buzzer_level(100), 0.25f);
  EXPECT_FLOAT_EQ(buzzer_level(50), 0.0625f);
  EXPECT_FLOAT_EQ(buzzer_level(10), 0.0025f);
  EXPECT_EQ(buzzer_level(0), 0.0f);
  EXPECT_EQ(buzzer_level(-10), 0.0f);
  EXPECT_FLOAT_EQ(buzzer_level(300), 0.25f);
}

TEST(HourBeep, OncePerHour) {
  HourBeep beep;
  EXPECT_FALSE(beep.due(11, 59));
  EXPECT_TRUE(beep.due(12, 0));
  EXPECT_FALSE(beep.due(12, 0));
  EXPECT_FALSE(beep.due(12, 1));
  EXPECT_TRUE(beep.due(13, 0));
}

TEST(ClockDisplay, FadesTheChangedDigitOutAndIn) {
  ClockDisplay display = awake_display();
  display.set_brightness(1.0f);
  display.set_time(12, 0, 1, 0);
  display.get_picture(0);
  display.set_digit_effect(Effect::FADE);
  display.set_time(12, 0, 2, 1000);
  auto expect = [&display](uint32_t now, uint8_t digit, uint16_t lit_us) {
    const Picture picture = display.get_picture(now);
    EXPECT_EQ(picture.digits, (Digits{1, 2, 0, 0, 0, digit})) << now;
    EXPECT_EQ(picture.lit_us, (LitTimes{SLOT_US, SLOT_US, SLOT_US, SLOT_US, SLOT_US, lit_us})) << now;
    EXPECT_EQ(picture.old_lit_us, all_lit(0)) << now;
  };
  expect(1000, 1, SLOT_US);
  expect(1100, 1, HALF_FADED);
  expect(1200, 2, 0);
  expect(1300, 2, HALF_FADED);
  EXPECT_TRUE(display.is_animating());
  expect(1400, 2, SLOT_US);
  EXPECT_FALSE(display.is_animating());
}

TEST(ClockDisplay, CrossfadesWithTheSameBrightness) {
  ClockDisplay display = awake_display();
  display.set_brightness(1.0f);
  display.set_tube_scale(5, 0.8f);
  display.set_time(12, 0, 1, 0);
  display.get_picture(0);
  display.set_digit_effect(Effect::CROSSFADE);
  display.set_time(12, 0, 2, 1000);
  for (uint32_t now = 1000; now <= 1400; now += 10) {
    const Picture picture = display.get_picture(now);
    EXPECT_EQ(picture.digits, (Digits{1, 2, 0, 0, 0, 2}));
    EXPECT_EQ(picture.old_lit_us[0], 0);
    EXPECT_EQ(picture.lit_us[5] + picture.old_lit_us[5], 800);
    if (now == 1200) {
      EXPECT_EQ(picture.old_digits[5], 1);
      EXPECT_EQ(picture.lit_us[5], 400);
    }
  }
  EXPECT_EQ(display.get_picture(1400).lit_us[5], 800);
}

TEST(ClockDisplay, OtherPicturesDontFade) {
  for (int i = 0; i < 2; i++) {
    ClockDisplay display = awake_display();
    display.set_brightness(1.0f);
    display.set_time(12, 0, 1, 0);
    display.get_picture(0);
    display.set_digit_effect(Effect::CROSSFADE);
    display.set_time(12, 0, 2, 1000);
    if (i == 0) {
      display.set_calibrating(true);
    } else {
      display.set_sleep_fade(false);
      display.set_awake(false, 1000);
    }
    const Picture picture = display.get_picture(1100);
    EXPECT_EQ(picture.lit_us, all_lit(SLOT_US)) << i;
    EXPECT_EQ(picture.old_lit_us, all_lit(0)) << i;
  }
}

TEST(ClockDisplay, DotsLightUpForTheirDuration) {
  struct Case {
    DotsMode mode;
    uint32_t duration;
    bool even_start, even_end, odd_start, odd_end;  // in an even and an odd second: at 0 and at 300 ms
  };
  for (const Case &c : {Case{DotsMode::EVERY_2_SECONDS, 1000, true, true, false, false},
                        Case{DotsMode::EVERY_2_SECONDS, 300, true, false, false, false},
                        Case{DotsMode::EVERY_SECOND, 300, true, false, true, false},
                        Case{DotsMode::EVERY_SECOND, 1000, true, true, true, true},
                        Case{DotsMode::STEADY, 300, true, true, true, true}, Case{DotsMode::OFF, 300, false, false, false, false}}) {
    ClockDisplay display = awake_display();
    display.set_brightness(1.0f);
    display.set_dots_mode(c.mode);
    display.set_dots_duration(c.duration);
    // no dots without the time
    EXPECT_EQ(display.get_dot_level(0, 0), 0.0f);
    for (uint8_t dot = 0; dot < DOT_COUNT; dot++) {
      display.set_time(12, 0, 2, 2000);
      display.set_time(12, 0, 2, 2200);  // still the same second
      EXPECT_EQ(display.get_dot_level(dot, 2000) > 0, c.even_start);
      EXPECT_EQ(display.get_dot_level(dot, 2299) > 0, c.even_start);
      EXPECT_EQ(display.get_dot_level(dot, 2300) > 0, c.even_end);
      display.set_time(12, 0, 3, 3000);
      EXPECT_EQ(display.get_dot_level(dot, 3000) > 0, c.odd_start);
      EXPECT_EQ(display.get_dot_level(dot, 3300) > 0, c.odd_end);
    }
    // also in the animations
    display.set_time(12, 0, 4, 4000);
    display.set_awake(false, 4000);
    EXPECT_EQ(display.get_dot_level(0, 4100) > 0, c.mode != DotsMode::OFF);
    display.get_picture(6000);
    display.set_awake(true, 7000);
    EXPECT_EQ(display.get_dot_level(0, 8400) > 0, c.mode != DotsMode::OFF);
  }
}

TEST(ClockDisplay, ShowsTheTimeWithoutSeconds) {
  constexpr uint8_t _ = BLANK;
  ClockDisplay display = awake_display();
  display.set_brightness(1.0f);
  display.set_show_seconds(false);
  display.set_time(12, 34, 28, 0);
  EXPECT_EQ(display.get_picture(0).digits, (Digits{1, 2, 3, 4, _, _}));
  EXPECT_EQ(display.get_dot_level(0, 0), 1.0f);
  EXPECT_EQ(display.get_dot_level(1, 0), 0.0f);
  // the dots still follow the seconds
  display.set_time(12, 34, 29, 1000);
  EXPECT_EQ(display.get_dot_level(0, 1000), 0.0f);
  // the effect of the whole display comes though no digit changes
  display.set_display_interval(1);
  display.set_display_effect(Effect::SHIFT_LEFT);
  display.set_time(12, 34, 30, 2000);
  display.set_time(12, 34, 30, 2050);
  EXPECT_EQ(display.get_picture(2050).digits, (Digits{2, 3, 4, _, _, _}));
  EXPECT_EQ(display.get_picture(2600).digits, (Digits{1, 2, 3, 4, _, _}));
  EXPECT_FALSE(display.is_animating());
  // changes at once
  display.set_show_seconds(true);
  display.set_time(12, 34, 30, 2700);
  EXPECT_EQ(display.get_picture(2700).digits, (Digits{1, 2, 3, 4, 3, 0}));
}
