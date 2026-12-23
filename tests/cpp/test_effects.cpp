#include <vector>

#include <gtest/gtest.h>

#include "effects.h"

using namespace esphome::nixie_tubes;

constexpr uint8_t _ = BLANK;
constexpr Digits FROM{1, 2, 3, 4, 5, 6}, TO{1, 2, 3, 4, 6, 7};
// shortly before millis() overflows
constexpr uint32_t START = 0xFFFFFF00;

/// The different pictures of an effect, and after how many ms it is over.
struct Pictures {
  std::vector<Digits> pictures;
  uint32_t duration{0};
};

Pictures play(Effect effect, bool every_tube) {
  Pictures result;
  Digits out;
  for (; !effect_frame(effect, every_tube, FROM, TO, result.duration, out); result.duration++) {
    if (result.pictures.empty() || result.pictures.back() != out)
      result.pictures.push_back(out);
  }
  EXPECT_EQ(out, TO);
  return result;
}

TEST(Effect, NoneOrUnknownIsOverAtOnce) {
  EXPECT_EQ(play(Effect::NONE, false).duration, 0);
  EXPECT_EQ(play(static_cast<Effect>(99), false).duration, 0);
}

TEST(Effect, ShiftLeft) {
  const Pictures shift = play(Effect::SHIFT_LEFT, true);
  EXPECT_EQ(shift.duration, 600);
  EXPECT_EQ(shift.pictures, (std::vector<Digits>{{2, 3, 4, 5, 6, _}, {3, 4, 5, 6, _, 1}, {4, 5, 6, _, 1, 2},
                                                 {5, 6, _, 1, 2, 3}, {6, _, 1, 2, 3, 4}, {_, 1, 2, 3, 4, 6}}));
}

TEST(Effect, ShiftRight) {
  const Pictures shift = play(Effect::SHIFT_RIGHT, true);
  EXPECT_EQ(shift.duration, 600);
  EXPECT_EQ(shift.pictures, (std::vector<Digits>{{_, 1, 2, 3, 4, 5}, {7, _, 1, 2, 3, 4}, {6, 7, _, 1, 2, 3},
                                                 {4, 6, 7, _, 1, 2}, {3, 4, 6, 7, _, 1}, {2, 3, 4, 6, 7, _}}));
}

TEST(Effect, FlipAll) {
  const Pictures changed = play(Effect::FLIP_ALL, false), every = play(Effect::FLIP_ALL, true);
  EXPECT_EQ(changed.duration, 500);
  EXPECT_EQ(every.duration, 500);
  ASSERT_EQ(changed.pictures.size(), 10);
  ASSERT_EQ(every.pictures.size(), 10);
  for (uint8_t i = 0; i < 10; i++) {
    EXPECT_EQ(changed.pictures[i], (Digits{1, 2, 3, 4, i, i}));
    EXPECT_EQ(every.pictures[i], all_tubes(i));
  }
}

TEST(Effect, FlipInSequence) {
  const Pictures changed = play(Effect::FLIP_SEQUENCE, false);
  EXPECT_EQ(changed.duration, 200);
  EXPECT_EQ(changed.pictures.front(), (Digits{1, 2, 3, 4, 0, 6}));
  EXPECT_EQ(changed.pictures.back(), (Digits{1, 2, 3, 4, 6, 9}));
  EXPECT_EQ(play(Effect::FLIP_SEQUENCE, true).duration, 600);
}

TEST(Animation, StartsDark) { EXPECT_EQ(Animation().update(0), all_tubes(BLANK)); }

TEST(Animation, OnlyANewTargetStartsAnEffect) {
  Animation animation;
  animation.show(FROM, Effect::NONE, false, START);
  EXPECT_EQ(animation.update(START), FROM);
  EXPECT_FALSE(animation.is_running());
  animation.show(FROM, Effect::FLIP_ALL, true, START);
  EXPECT_FALSE(animation.is_running());

  animation.show(TO, Effect::FLIP_ALL, false, START);
  EXPECT_EQ(animation.update(START + 270), (Digits{1, 2, 3, 4, 5, 5}));
  EXPECT_TRUE(animation.is_running());
  EXPECT_EQ(animation.update(START + 500), TO);
  EXPECT_FALSE(animation.is_running());
}

TEST(Animation, ANewTargetReplacesARunningEffect) {
  Animation animation;
  animation.show(FROM, Effect::FLIP_ALL, true, START);
  animation.show(TO, Effect::NONE, false, START + 10);
  EXPECT_EQ(animation.update(START + 10), TO);
  EXPECT_FALSE(animation.is_running());
}

TEST(WakeFrame, RollsAndSettlesFromTheLeft) {
  EXPECT_EQ(wake_frame(FROM, 0), (Digits{0, _, _, _, _, _}));
  EXPECT_EQ(wake_frame(FROM, 250), (Digits{5, 8, 1, _, _, _}));
  EXPECT_EQ(wake_frame(FROM, 749), (Digits{4, 7, 0, 3, 6, 9}));
  EXPECT_EQ(wake_frame(FROM, 750), (Digits{1, 8, 1, 4, 7, 0}));
  EXPECT_EQ(wake_frame(FROM, WAKE_MS - 1), (Digits{1, 2, 3, 4, 5, 4}));
  EXPECT_EQ(wake_frame(FROM, WAKE_MS), FROM);
  // nothing to show while the time is not known
  EXPECT_EQ(wake_frame(all_tubes(BLANK), 700), all_tubes(BLANK));
}

TEST(DisplayEffect, RunsAsOftenAsChosen) {
  const int per_hour[] = {120, 60, 30, 12, 6, 3, 2, 0};
  for (int option = 0; option < 8; option++) {
    int due = 0;
    for (int second = 0; second < 3600; second++)
      due += display_effect_due(option, second / 60, second % 60);
    EXPECT_EQ(due, per_hour[option]) << option;
  }
}

TEST(Protection, GoesThroughAllDigitsAndEndsByItself) {
  Protection protection;
  EXPECT_FALSE(protection.update(0));
  protection.start(TUBE_COUNT, BLANK, 60000, START);
  for (uint32_t t = 0; t < 60000; t += 100) {
    ASSERT_TRUE(protection.update(START + t));
    ASSERT_EQ(protection.digit(START + t), t / 1000 % 10);
  }
  EXPECT_EQ(protection.tube(), TUBE_COUNT);
  EXPECT_FALSE(protection.update(START + 60000));
  EXPECT_FALSE(protection.is_active());
}

TEST(Protection, OfOneDigitCanBeStopped) {
  Protection protection;
  protection.start(2, 7, 60000, 0);
  EXPECT_TRUE(protection.update(5000));
  EXPECT_EQ(protection.digit(5000), 7);
  EXPECT_EQ(protection.tube(), 2);
  protection.stop();
  EXPECT_FALSE(protection.update(5001));
}
