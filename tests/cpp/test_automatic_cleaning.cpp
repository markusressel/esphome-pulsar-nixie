#include <gtest/gtest.h>

#include <vector>

#include "tube_wear.h"

using namespace esphome::nixie_tubes;

constexpr uint32_t MINUTE = 60000;
constexpr uint32_t HOUR = 60 * MINUTE;
/// After the rest at the start of the clock
constexpr uint32_t READY = 5 * MINUTE;
/// More than the default threshold
constexpr double NEGLECTED = 30.0;

/// Cleans by itself, and shows the time. The first rest is over.
ClockDisplay automatic_display() {
  ClockDisplay display;
  display.set_awake(true, 0U - 1500);
  display.set_brightness(1.0f);
  display.set_time(12, 0, 0, 0);
  display.set_automatic_cleaning(true);
  display.get_picture(READY);
  return display;
}

/// Whether a neglected digit is cleaned now
bool starts(ClockDisplay &display, uint32_t now, double neglect_hours = NEGLECTED) {
  display.clean_if_neglected(2, 7, neglect_hours, now);
  return display.get_picture(now).cleaning;
}

TEST(AutomaticCleaning, CleansOneDigitForAMinute) {
  ClockDisplay display = automatic_display();
  EXPECT_FALSE(display.get_picture(READY).cleaning);
  display.clean_if_neglected(2, 7, NEGLECTED, READY);
  const Picture picture = display.get_picture(READY);
  EXPECT_TRUE(picture.cleaning);
  EXPECT_EQ(picture.only_tube, 2);
  EXPECT_EQ(picture.digits[2], 7);
  EXPECT_TRUE(display.get_picture(READY + MINUTE - 1).cleaning);
  EXPECT_FALSE(display.get_picture(READY + MINUTE).cleaning);
}

TEST(AutomaticCleaning, IsOffAtFirst) {
  ClockDisplay display;
  display.get_picture(READY);
  EXPECT_FALSE(starts(display, READY));
  display.set_automatic_cleaning(true);
  EXPECT_TRUE(starts(display, READY));
  // also ends a running one
  display.set_automatic_cleaning(false);
  EXPECT_FALSE(display.get_picture(READY + 1).cleaning);
}

TEST(AutomaticCleaning, StartsAtTheThreshold) {
  ClockDisplay display = automatic_display();
  EXPECT_FALSE(starts(display, READY, 23.9));
  EXPECT_TRUE(starts(display, READY, 24.0));

  display = automatic_display();
  display.set_cleaning_threshold(6.0f);
  EXPECT_FALSE(starts(display, READY, 5.9));
  EXPECT_TRUE(starts(display, READY, 6.0));
}

TEST(AutomaticCleaning, WaitsForAsMuchNeglectAsARunTakesAway) {
  ClockDisplay display = automatic_display();
  display.set_neglect_per_run(40.0f);
  EXPECT_FALSE(starts(display, READY, 39.9));
  EXPECT_TRUE(starts(display, READY, 40.0));

  // the threshold still counts if it is higher
  display = automatic_display();
  display.set_neglect_per_run(1.0f);
  EXPECT_FALSE(starts(display, READY, 23.9));
  EXPECT_TRUE(starts(display, READY, 24.0));
}

TEST(AutomaticCleaning, WorksWhileTheTubesAreOff) {
  ClockDisplay display;
  display.set_automatic_cleaning(true);
  display.get_picture(READY);
  EXPECT_TRUE(starts(display, READY));
  EXPECT_TRUE(display.is_lit(READY));
}

TEST(AutomaticCleaning, GivesWayToWhatHasAnEnd) {
  struct Case {
    const char *name;
    void (*begin)(ClockDisplay &);
    void (*end)(ClockDisplay &);
  };
  const Case cases[] = {
      {"prevented", [](ClockDisplay &d) { d.set_cleaning_prevented(true, READY); },
       [](ClockDisplay &d) { d.set_cleaning_prevented(false, READY); }},
      {"calibrating", [](ClockDisplay &d) { d.set_calibrating(true); }, [](ClockDisplay &d) { d.set_calibrating(false); }},
      {"timer", [](ClockDisplay &d) { d.start_timer(600, READY); }, [](ClockDisplay &d) { d.stop_timer(READY); }},
      {"values", [](ClockDisplay &d) { d.show_values("binary", MINUTE, READY); },
       [](ClockDisplay &d) { d.show_values("", 0, READY); }},
      {"text", [](ClockDisplay &d) { d.show_text("42", MINUTE, READY); }, [](ClockDisplay &d) { d.show_text("", 0, READY); }},
  };
  for (const Case &c : cases) {
    SCOPED_TRACE(c.name);
    // none starts
    ClockDisplay display = automatic_display();
    c.begin(display);
    EXPECT_FALSE(starts(display, READY));
    c.end(display);
    EXPECT_TRUE(starts(display, READY));
    // a running one ends at once
    c.begin(display);
    EXPECT_FALSE(display.get_picture(READY).cleaning);
    // and doesn't go on
    c.end(display);
    EXPECT_FALSE(display.get_picture(READY + 1).cleaning);
  }
}

TEST(AutomaticCleaning, DoesNotWaitForWhatStays) {
  ClockDisplay display = automatic_display();
  display.show_text("42", 0, READY);
  EXPECT_TRUE(starts(display, READY));

  display = automatic_display();
  display.set_face(Face::BINARY, READY);
  EXPECT_TRUE(starts(display, READY));

  // a value of the schedule
  display = automatic_display();
  display.set_date(24, 12, 2026);
  display.set_date_format(DateFormat::DAY_FIRST);
  display.set_time(12, 0, 30, READY);
  ASSERT_EQ(display.get_picture(READY).digits, (Digits{2, 4, 1, 2, 2, 6}));
  EXPECT_TRUE(starts(display, READY));
}

TEST(AutomaticCleaning, RestsAfterTheStartOfTheClock) {
  ClockDisplay display;
  display.set_automatic_cleaning(true);
  EXPECT_FALSE(starts(display, 0));
  EXPECT_FALSE(starts(display, READY - 1));
  display.get_picture(READY);
  EXPECT_TRUE(starts(display, READY));
}

TEST(AutomaticCleaning, RestsAfterARun) {
  for (const uint32_t start : {READY, 0U - 30000, 0U - 2 * MINUTE}) {  // also when the milliseconds wrap around
    SCOPED_TRACE(start);
    ClockDisplay display = automatic_display();
    display.get_picture(start);
    ASSERT_TRUE(starts(display, start));
    const uint32_t end = start + MINUTE;
    display.get_picture(end);
    EXPECT_FALSE(starts(display, end));
    EXPECT_FALSE(starts(display, end + 4 * MINUTE - 1));
    display.get_picture(end + 4 * MINUTE);
    EXPECT_TRUE(starts(display, end + 4 * MINUTE));

    // from the end of a run that was stopped too
    const uint32_t stop = end + 4 * MINUTE + 10000;
    display.set_cleaning_prevented(true, stop);
    display.get_picture(stop);
    display.set_cleaning_prevented(false, stop);
    EXPECT_FALSE(starts(display, stop + 4 * MINUTE - 1));
    display.get_picture(stop + 4 * MINUTE);
    EXPECT_TRUE(starts(display, stop + 4 * MINUTE));
  }
}

TEST(AutomaticCleaning, RestsBetweenRunsOnlyWhileTheTubesAreOn) {
  ClockDisplay display = automatic_display();
  ASSERT_TRUE(starts(display, READY));
  constexpr uint32_t END = READY + MINUTE;
  display.get_picture(END);
  EXPECT_FALSE(starts(display, END));
  display.set_awake(false, END);
  ASSERT_TRUE(starts(display, END));
  // switched on again right after a run: the time stays for 4 minutes
  display.get_picture(END + MINUTE);
  display.set_awake(true, END + MINUTE);
  EXPECT_FALSE(starts(display, END + MINUTE));
  display.get_picture(END + 5 * MINUTE);
  EXPECT_TRUE(starts(display, END + 5 * MINUTE));

  // the rest after a stop by hand stays
  display.stop_protection(END + 5 * MINUTE);
  display.set_awake(false, END + 5 * MINUTE);
  EXPECT_FALSE(starts(display, END + 10 * MINUTE));
}

TEST(AutomaticCleaning, WaitsAnHourAfterSomebodyHasStoppedIt) {
  for (const uint32_t start : {READY, 0U - 30 * MINUTE}) {
    SCOPED_TRACE(start);
    ClockDisplay display = automatic_display();
    display.get_picture(start);
    ASSERT_TRUE(starts(display, start));
    display.stop_protection(start);
    EXPECT_FALSE(display.is_protecting());
    EXPECT_FALSE(starts(display, start));
    EXPECT_FALSE(starts(display, start + 5 * MINUTE));
    EXPECT_FALSE(starts(display, start + HOUR - 1));
    display.get_picture(start + HOUR);
    EXPECT_TRUE(starts(display, start + HOUR));
  }
}

TEST(AutomaticCleaning, DoesNotRestAfterACleaningByHand) {
  ClockDisplay display = automatic_display();
  // ESPHome switches the switch off at every start
  display.stop_protection(READY);
  EXPECT_TRUE(starts(display, READY));

  display = automatic_display();
  display.start_protection(0, 5, MINUTE, READY);
  display.stop_protection(READY);
  EXPECT_TRUE(starts(display, READY));
}

TEST(AutomaticCleaning, ACleaningByHandIgnoresAllOfIt) {
  ClockDisplay display;
  display.set_cleaning_prevented(true, 0);
  ASSERT_TRUE(display.request_protection("1", "5", 1, 0));
  EXPECT_TRUE(display.get_picture(0).cleaning);
  // and no automatic one replaces it
  display.set_cleaning_prevented(false, 0);
  display.set_automatic_cleaning(true);
  display.get_picture(READY);
  display.start_protection(0, 5, 10 * MINUTE, READY);
  display.clean_if_neglected(2, 7, NEGLECTED, READY);
  EXPECT_EQ(display.get_picture(READY).only_tube, 0);
}

TEST(AutomaticCleaning, ACleaningByHandReplacesAnAutomaticOne) {
  ClockDisplay display = automatic_display();
  ASSERT_TRUE(starts(display, READY));
  EXPECT_FALSE(display.is_busy());
  display.start_protection(0, 5, 10 * MINUTE, READY + 1000);
  EXPECT_TRUE(display.is_busy());
  display.set_cleaning_prevented(true, READY + 2000);
  display.set_automatic_cleaning(false);
  EXPECT_EQ(display.get_picture(READY + 10 * MINUTE).only_tube, 0);
  EXPECT_FALSE(display.get_picture(READY + 10 * MINUTE + 1000).cleaning);
}

TEST(AutomaticCleaning, IsPreventedForADay) {
  constexpr uint32_t DAY = 24 * HOUR;
  for (const uint32_t start : {READY, 0U - HOUR}) {  // also when the milliseconds wrap around
    SCOPED_TRACE(start);
    ClockDisplay display = automatic_display();
    EXPECT_FALSE(display.is_cleaning_prevented());
    display.set_cleaning_prevented(true, start);
    display.get_picture(start);
    EXPECT_TRUE(display.is_cleaning_prevented());
    display.get_picture(start + 23 * HOUR);
    EXPECT_TRUE(display.is_cleaning_prevented());
    // from now on again
    display.set_cleaning_prevented(true, start + 23 * HOUR);
    display.get_picture(start + 23 * HOUR + DAY - 1);
    EXPECT_TRUE(display.is_cleaning_prevented());
    display.get_picture(start + 23 * HOUR + DAY);
    EXPECT_FALSE(display.is_cleaning_prevented());
    EXPECT_TRUE(starts(display, start + 23 * HOUR + DAY));
  }
}

TEST(AutomaticCleaning, NothingComesBackAfterTheMillisecondsWrappedAround) {
  ClockDisplay display = automatic_display();
  ASSERT_TRUE(starts(display, READY));
  display.stop_protection(READY);
  display.set_cleaning_prevented(true, READY);
  display.get_picture(READY + 24 * HOUR);
  // 49.7 days after they began it is the same time again
  display.get_picture(READY + 1000);
  EXPECT_FALSE(display.is_cleaning_prevented());
  EXPECT_TRUE(starts(display, READY + 1000));
}

/// The display and the counters together, in the order of NixieTubes::loop()
class CleaningClock {
 public:
  explicit CleaningClock(const WearState &state) {
    this->wear_.set_state(state);
    this->display_.set_automatic_cleaning(true);
  }
  void run(uint32_t duration_ms) {
    for (uint32_t t = 0; t < duration_ms; t += 100) {
      this->now_ += 100;
      const Picture picture = this->display_.get_picture(this->now_);
      if (picture.cleaning && !this->cleaning_)
        this->runs_.push_back({this->now_, picture.only_tube, picture.digits[0]});
      this->cleaning_ = picture.cleaning;
      if (this->wear_.update(picture, this->now_)) {
        const TubeDigit worst = this->wear_.get_most_neglected();
        this->display_.clean_if_neglected(worst.tube, worst.digit, this->wear_.get_neglect_hours(worst.tube, worst.digit),
                                          this->now_);
      }
    }
  }

  struct Run {
    uint32_t start;
    uint8_t tube;
    uint8_t digit;
  };
  ClockDisplay display_;
  TubeWear wear_;
  uint32_t now_{0};
  bool cleaning_{false};
  std::vector<Run> runs_;
};

TEST(AutomaticCleaning, CleansFromTheCountersOfTheWear) {
  WearState state;
  state.neglect_hours[0][7] = 26.0;
  state.neglect_hours[4][8] = 25.0;
  state.neglect_hours[2][9] = 23.0;
  CleaningClock clock(state);
  clock.display_.set_awake(true, 0);
  clock.run(HOUR);
  // each one once, although the most neglected one had more than the threshold until its run was counted
  ASSERT_EQ(clock.runs_.size(), 2);
  EXPECT_EQ(clock.runs_[0].tube, 0);
  EXPECT_EQ(clock.runs_[0].digit, 7);
  EXPECT_GE(clock.runs_[0].start, READY);
  EXPECT_LE(clock.runs_[0].start, READY + MINUTE + 1000);
  EXPECT_EQ(clock.runs_[1].tube, 4);
  EXPECT_EQ(clock.runs_[1].digit, 8);
  // a minute of cleaning and 4 minutes of rest
  EXPECT_GE(clock.runs_[1].start - clock.runs_[0].start, 5 * MINUTE);
  EXPECT_LE(clock.runs_[1].start - clock.runs_[0].start, 6 * MINUTE + 1000);
  // a minute takes away 6 hours
  EXPECT_NEAR(clock.wear_.get_neglect_hours(0, 7), 20.0, 0.1);
  EXPECT_NEAR(clock.wear_.get_neglect_hours(4, 8), 19.0, 0.1);
  EXPECT_NEAR(clock.wear_.get_neglect_hours(2, 9), 23.0, 0.1);
}

TEST(AutomaticCleaning, CleansOneAfterTheOtherWhileTheTubesAreOff) {
  WearState state;
  state.neglect_hours[0][7] = 32.0;
  state.neglect_hours[4][8] = 25.0;
  CleaningClock clock(state);
  clock.run(HOUR);
  // from the counters after each run, not from old ones
  ASSERT_EQ(clock.runs_.size(), 3);
  EXPECT_EQ(clock.runs_[0].tube, 0);
  EXPECT_EQ(clock.runs_[1].tube, 0);
  EXPECT_EQ(clock.runs_[2].tube, 4);
  EXPECT_LE(clock.runs_[2].start - clock.runs_[0].start, 2 * MINUTE + 1000);
  EXPECT_NEAR(clock.wear_.get_neglect_hours(0, 7), 20.0, 0.2);
  EXPECT_NEAR(clock.wear_.get_neglect_hours(4, 8), 19.0, 0.2);
}

TEST(AutomaticCleaning, AStoppedRunCountsPartly) {
  WearState state;
  state.neglect_hours[0][7] = 26.0;
  CleaningClock clock(state);
  while (clock.runs_.empty() && clock.now_ < HOUR)
    clock.run(100);
  clock.run(30000);
  clock.display_.set_cleaning_prevented(true, clock.now_);
  clock.run(HOUR);
  EXPECT_NEAR(clock.wear_.get_neglect_hours(0, 7), 23.0, 0.1);

  // below the threshold now, so it waits for its turn
  clock.display_.set_cleaning_prevented(false, clock.now_);
  clock.run(HOUR);
  EXPECT_EQ(clock.runs_.size(), 1);
}
