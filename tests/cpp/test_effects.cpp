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

TEST(Effect, DurationMatchesThePictures) {
  for (int i = 0; i < 5; i++)
    EXPECT_EQ(effect_duration(static_cast<Effect>(i)), play(static_cast<Effect>(i), true).duration) << i;
}

TEST(NumberDigits, AreOnTheRight) {
  EXPECT_EQ(number_digits(1013, 2), (Digits{_, _, 1, 0, 1, 3}));
  EXPECT_EQ(number_digits(5, 2), (Digits{_, _, _, _, 0, 5}));
  EXPECT_EQ(number_digits(0, 2), (Digits{_, _, _, _, 0, 0}));
  EXPECT_EQ(number_digits(1234567, 2), (Digits{2, 3, 4, 5, 6, 7}));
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

TEST(SwitchAnimation, Roll) {
  auto frame = [](uint32_t elapsed) { return switch_frame(SwitchAnimation::ROLL, FROM, elapsed); };
  EXPECT_EQ(frame(0), (Digits{0, _, _, _, _, _}));
  EXPECT_EQ(frame(250), (Digits{5, 8, 1, _, _, _}));
  EXPECT_EQ(frame(749), (Digits{4, 7, 0, 3, 6, 9}));
  EXPECT_EQ(frame(750), (Digits{1, 8, 1, 4, 7, 0}));
  EXPECT_EQ(frame(1499), (Digits{1, 2, 3, 4, 5, 4}));
}

TEST(SwitchAnimation, OneByOne) {
  auto frame = [](uint32_t elapsed) { return switch_frame(SwitchAnimation::ONE_BY_ONE, FROM, elapsed); };
  EXPECT_EQ(frame(149), all_tubes(BLANK));
  EXPECT_EQ(frame(150), (Digits{1, _, _, _, _, _}));
  EXPECT_EQ(frame(899), (Digits{1, 2, 3, 4, 5, _}));
}

TEST(SwitchAnimation, Center) {
  auto frame = [](uint32_t elapsed) { return switch_frame(SwitchAnimation::CENTER, FROM, elapsed); };
  EXPECT_EQ(frame(299), all_tubes(BLANK));
  EXPECT_EQ(frame(300), (Digits{_, _, 3, 4, _, _}));
  EXPECT_EQ(frame(600), (Digits{_, 2, 3, 4, 5, _}));
}

TEST(SwitchAnimation, Count) {
  auto frame = [](uint32_t elapsed) { return switch_frame(SwitchAnimation::COUNT, {0, 9, 3, 4, 5, 6}, elapsed); };
  EXPECT_EQ(frame(0), all_tubes(0));
  EXPECT_EQ(frame(450), (Digits{0, 4, 3, 4, 4, 4}));
  EXPECT_EQ(frame(899), (Digits{0, 8, 3, 4, 5, 6}));
}

TEST(SwitchAnimation, Slide) {
  auto frame = [](uint32_t elapsed) { return switch_frame(SwitchAnimation::SLIDE, FROM, elapsed); };
  EXPECT_EQ(frame(0), all_tubes(BLANK));
  EXPECT_EQ(frame(150), (Digits{_, _, _, _, _, 1}));
  EXPECT_EQ(frame(899), (Digits{_, 1, 2, 3, 4, 5}));
}

TEST(SwitchAnimation, FlipSequence) {
  auto frame = [](uint32_t elapsed) { return switch_frame(SwitchAnimation::FLIP_SEQUENCE, FROM, elapsed); };
  EXPECT_EQ(frame(0), (Digits{0, 2, 3, 4, 5, 6}));
  EXPECT_EQ(frame(99), (Digits{9, 2, 3, 4, 5, 6}));
  EXPECT_EQ(frame(100), (Digits{1, 0, 3, 4, 5, 6}));
  EXPECT_EQ(frame(599), (Digits{1, 2, 3, 4, 5, 9}));
}

TEST(SwitchAnimation, OneByOneFlip) {
  auto frame = [](uint32_t elapsed) { return switch_frame(SwitchAnimation::ONE_BY_ONE_FLIP, FROM, elapsed); };
  EXPECT_EQ(frame(0), (Digits{0, _, _, _, _, _}));
  EXPECT_EQ(frame(170), (Digits{1, 7, _, _, _, _}));
  EXPECT_EQ(frame(599), (Digits{1, 2, 3, 4, 5, 9}));
}

TEST(SwitchAnimation, CenterFlip) {
  auto frame = [](uint32_t elapsed) { return switch_frame(SwitchAnimation::CENTER_FLIP, FROM, elapsed); };
  EXPECT_EQ(frame(0), (Digits{_, _, 0, 0, _, _}));
  EXPECT_EQ(frame(170), (Digits{_, 7, 3, 4, 7, _}));
  EXPECT_EQ(frame(299), (Digits{9, 2, 3, 4, 5, 9}));
}

TEST(SwitchAnimation, AllEndWithTheDigitsAndStayDarkWithoutTheTime) {
  for (int i = 0; i < 9; i++) {
    const auto animation = static_cast<SwitchAnimation>(i);
    const uint32_t duration = switch_duration(animation);
    EXPECT_EQ(switch_frame(animation, FROM, duration), FROM) << i;
    for (uint32_t elapsed = 0; elapsed < duration; elapsed += 50)
      EXPECT_EQ(switch_frame(animation, all_tubes(BLANK), elapsed), all_tubes(BLANK)) << i;
  }
  EXPECT_EQ(switch_frame(SwitchAnimation::NONE, FROM, 0), FROM);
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
