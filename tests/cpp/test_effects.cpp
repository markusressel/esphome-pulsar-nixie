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

TEST(Effect, FadeShowsTheOldDigitsAndThenTheNewOnes) {
  const Pictures fade = play(Effect::FADE, false), crossfade = play(Effect::CROSSFADE, false);
  EXPECT_EQ(fade.duration, 400);
  EXPECT_EQ(fade.pictures, (std::vector<Digits>{FROM, TO}));
  EXPECT_EQ(crossfade.duration, 400);
  EXPECT_EQ(crossfade.pictures, (std::vector<Digits>{TO}));
}

TEST(Effect, FadeDarkensTheChangedOrAllTubes) {
  using Levels = std::array<float, TUBE_COUNT>;
  auto levels = [](bool every_tube, uint32_t elapsed) { return effect_fading(Effect::FADE, every_tube, FROM, TO, elapsed).levels; };
  EXPECT_EQ(levels(false, 0), (Levels{1, 1, 1, 1, 1, 1}));
  EXPECT_EQ(levels(false, 100), (Levels{1, 1, 1, 1, 0.5f, 0.5f}));
  EXPECT_EQ(levels(false, 200), (Levels{1, 1, 1, 1, 0, 0}));
  EXPECT_EQ(levels(true, 300), (Levels{0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f}));
  EXPECT_EQ(levels(true, 400), (Levels{1, 1, 1, 1, 1, 1}));
}

TEST(Effect, CrossfadeOnlyBlendsTheChangedDigits) {
  const Fading fading = effect_fading(Effect::CROSSFADE, true, FROM, TO, 100);
  EXPECT_EQ(fading.old_digits, (Digits{_, _, _, _, 5, 6}));
  EXPECT_EQ(fading.levels, Fading{}.levels);
  EXPECT_EQ(fading.shares, (std::array<float, TUBE_COUNT>{1, 1, 1, 1, 0.25f, 0.25f}));
  EXPECT_EQ(effect_fading(Effect::CROSSFADE, true, FROM, TO, 400).shares, Fading{}.shares);
}

TEST(Effect, DigitsAreDarkerWhileTheyFlip) {
  using Levels = std::array<float, TUBE_COUNT>;
  constexpr float F = FLIP_LEVEL;
  EXPECT_EQ(effect_fading(Effect::FLIP_ALL, false, FROM, TO, 499).levels, (Levels{1, 1, 1, 1, F, F}));
  EXPECT_EQ(effect_fading(Effect::FLIP_ALL, true, FROM, TO, 499).levels, (Levels{F, F, F, F, F, F}));
  EXPECT_EQ(effect_fading(Effect::FLIP_ALL, true, FROM, TO, 500).levels, Fading{}.levels);
  EXPECT_EQ(effect_fading(Effect::FLIP_SEQUENCE, false, FROM, TO, 150).levels, (Levels{1, 1, 1, 1, 1, F}));
  EXPECT_EQ(effect_fading(Effect::FLIP_SEQUENCE, true, FROM, TO, 150).levels, (Levels{1, F, 1, 1, 1, 1}));
  EXPECT_EQ(effect_fading(Effect::SHIFT_LEFT, true, FROM, TO, 150).levels, Fading{}.levels);
}

TEST(Effect, NewDigitsGlow) {
  EXPECT_EQ(play(Effect::GLOW, false).pictures, (std::vector<Digits>{TO}));
  const Fading fading = effect_fading(Effect::GLOW, false, FROM, TO, 200);
  EXPECT_EQ(fading.glowing, (std::array<bool, TUBE_COUNT>{false, false, false, false, true, true}));
  EXPECT_EQ(fading.glow, 0.25f);
  // nothing appears
  EXPECT_EQ(effect_fading(Effect::GLOW, false, FROM, {1, 2, 3, 4, 5, _}, 0).glow, 0.0f);
}

TEST(EffectOverPicture, MovesThePictureWithItsOwnEffect) {
  Digits digits = TO;
  Fading fading = effect_fading(Effect::CROSSFADE, false, FROM, TO, 100);
  fading.levels[5] = 0.5f;
  fading.glowing[4] = true;
  EXPECT_FALSE(effect_over_picture(Effect::SHIFT_LEFT, 50, digits, fading));
  EXPECT_EQ(digits, (Digits{2, 3, 4, 6, 7, _}));
  EXPECT_EQ(fading.old_digits[4], 6);
  EXPECT_EQ(fading.shares, (std::array<float, TUBE_COUNT>{1, 1, 1, 0.25f, 0.25f, 1}));
  EXPECT_EQ(fading.levels, (std::array<float, TUBE_COUNT>{1, 1, 1, 1, 0.5f, 1}));
  EXPECT_EQ(fading.glowing, (std::array<bool, TUBE_COUNT>{false, false, false, true, false, false}));
}

TEST(EffectOverPicture, ReplacesOrDarkensDigits) {
  Digits digits = TO;
  Fading fading;
  fading.levels[1] = fading.levels[5] = 0.5f;
  EXPECT_FALSE(effect_over_picture(Effect::FLIP_SEQUENCE, 130, digits, fading));
  EXPECT_EQ(digits, (Digits{1, 3, 3, 4, 6, 7}));
  EXPECT_EQ(fading.levels, (std::array<float, TUBE_COUNT>{1, FLIP_LEVEL, 1, 1, 1, 0.5f}));

  digits = TO;
  fading = {};
  fading.levels[5] = 0.5f;
  EXPECT_FALSE(effect_over_picture(Effect::FADE, 100, digits, fading));
  EXPECT_EQ(digits, TO);
  EXPECT_EQ(fading.levels, (std::array<float, TUBE_COUNT>{0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.25f}));
}

TEST(EffectOverPicture, LeavesThePictureAtTheEnd) {
  for (int i = 0; i < 8; i++) {
    const auto effect = static_cast<Effect>(i);
    Digits digits = TO;
    Fading fading;
    EXPECT_TRUE(effect_over_picture(effect, effect_duration(effect), digits, fading)) << i;
    EXPECT_EQ(digits, TO);
  }
}

TEST(Effect, DurationMatchesThePictures) {
  for (int i = 0; i < 8; i++)
    EXPECT_EQ(effect_duration(static_cast<Effect>(i)), play(static_cast<Effect>(i), true).duration) << i;
}

TEST(NumberDigits, AreOnTheRight) {
  EXPECT_EQ(number_digits(1013, 2), (Digits{_, _, 1, 0, 1, 3}));
  EXPECT_EQ(number_digits(5, 2), (Digits{_, _, _, _, 0, 5}));
  EXPECT_EQ(number_digits(0, 2), (Digits{_, _, _, _, 0, 0}));
  EXPECT_EQ(number_digits(1234567, 2), (Digits{2, 3, 4, 5, 6, 7}));
}

TEST(Speed, ConvertsTimes) {
  Speed speed;
  EXPECT_EQ(speed.to_normal(1234), 1234);
  EXPECT_EQ(speed.to_normal(UINT32_MAX), UINT32_MAX);
  speed.set_percent(200);
  EXPECT_EQ(speed.to_normal(300), 600);
  EXPECT_EQ(speed.to_real(600), 300);
  // no overflow, no division by zero
  EXPECT_EQ(speed.to_normal(UINT32_MAX), UINT32_MAX);
  speed.set_percent(0);
  EXPECT_EQ(speed.to_real(1), 100);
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
  EXPECT_EQ(frame(0), (Digits{1, _, _, _, _, _}));
  // the dot has its own step
  EXPECT_EQ(frame(449), (Digits{1, 2, _, _, _, _}));
  EXPECT_EQ(frame(450), (Digits{1, 2, 3, _, _, _}));
  EXPECT_EQ(frame(1049), (Digits{1, 2, 3, 4, 5, _}));
  EXPECT_EQ(frame(1050), FROM);
}

TEST(SwitchAnimation, Center) {
  auto frame = [](uint32_t elapsed) { return switch_frame(SwitchAnimation::CENTER, FROM, elapsed); };
  EXPECT_EQ(frame(0), (Digits{_, _, 3, 4, _, _}));
  EXPECT_EQ(frame(599), (Digits{_, _, 3, 4, _, _}));
  EXPECT_EQ(frame(600), (Digits{_, 2, 3, 4, 5, _}));
  EXPECT_EQ(frame(900), FROM);
}

TEST(SwitchAnimation, Count) {
  auto frame = [](uint32_t elapsed) { return switch_frame(SwitchAnimation::COUNT, {0, 9, 3, 4, 5, 6}, elapsed); };
  EXPECT_EQ(frame(0), all_tubes(0));
  EXPECT_EQ(frame(450), (Digits{0, 4, 3, 4, 4, 4}));
  EXPECT_EQ(frame(899), (Digits{0, 8, 3, 4, 5, 6}));
}

TEST(SwitchAnimation, Slide) {
  auto frame = [](uint32_t elapsed) { return switch_frame(SwitchAnimation::SLIDE, FROM, elapsed); };
  EXPECT_EQ(frame(0), (Digits{_, _, _, _, _, 1}));
  EXPECT_EQ(frame(749), (Digits{_, 1, 2, 3, 4, 5}));
  EXPECT_EQ(frame(750), FROM);
}

TEST(SwitchAnimation, FlipSequence) {
  auto frame = [](uint32_t elapsed) { return switch_frame(SwitchAnimation::FLIP_SEQUENCE, FROM, elapsed); };
  // time to fade in before
  EXPECT_EQ(frame(0), FROM);
  EXPECT_EQ(frame(299), FROM);
  EXPECT_EQ(frame(300), (Digits{0, 2, 3, 4, 5, 6}));
  EXPECT_EQ(frame(399), (Digits{9, 2, 3, 4, 5, 6}));
  EXPECT_EQ(frame(400), (Digits{1, 0, 3, 4, 5, 6}));
  EXPECT_EQ(frame(899), (Digits{1, 2, 3, 4, 5, 9}));
}

TEST(SwitchAnimation, OneByOneFlip) {
  auto frame = [](uint32_t elapsed) { return switch_frame(SwitchAnimation::ONE_BY_ONE_FLIP, FROM, elapsed); };
  EXPECT_EQ(frame(0), (Digits{0, _, _, _, _, _}));
  EXPECT_EQ(frame(170), (Digits{1, 7, _, _, _, _}));
  EXPECT_EQ(frame(250), (Digits{1, 2, _, _, _, _}));
  EXPECT_EQ(frame(799), (Digits{1, 2, 3, 4, 5, 9}));
}

TEST(SwitchAnimation, CenterFlip) {
  auto frame = [](uint32_t elapsed) { return switch_frame(SwitchAnimation::CENTER_FLIP, FROM, elapsed); };
  EXPECT_EQ(frame(0), (Digits{_, _, 0, 0, _, _}));
  EXPECT_EQ(frame(170), (Digits{_, _, 3, 4, _, _}));
  EXPECT_EQ(frame(270), (Digits{_, 7, 3, 4, 7, _}));
  EXPECT_EQ(frame(399), (Digits{9, 2, 3, 4, 5, 9}));
}

TEST(SwitchAnimation, SlotMachine) {
  auto frame = [](uint32_t elapsed) { return switch_frame(SwitchAnimation::SLOT_MACHINE, {1, 2, _, 4, 5, 0}, elapsed); };
  // all of them roll at once, a dark tube stays dark
  EXPECT_EQ(frame(0), (Digits{3, 8, _, 6, 1, 9}));
  // the first one stops, the next one moves to its last digit but one
  EXPECT_EQ(frame(999), (Digits{0, 0, _, 8, 4, 2}));
  EXPECT_EQ(frame(1000), (Digits{1, 1, _, 9, 4, 2}));
  EXPECT_EQ(frame(1200), (Digits{1, 2, _, 1, 0, 9}));
  EXPECT_EQ(frame(1600), (Digits{1, 2, _, 4, 4, 7}));
  EXPECT_EQ(frame(1999), (Digits{1, 2, _, 4, 5, 9}));
  EXPECT_EQ(frame(2000), (Digits{1, 2, _, 4, 5, 0}));
}

TEST(SwitchAnimation, SlotMachineSlowsDownWithoutLeavingOutADigit) {
  for (uint32_t tube = 0; tube < TUBE_COUNT; tube++) {
    const uint32_t stop = 1000 + tube * 200;
    std::vector<uint32_t> durations;
    uint8_t last = switch_frame(SwitchAnimation::SLOT_MACHINE, FROM, 0)[tube];
    uint32_t start = 0;
    for (uint32_t t = 1; t <= 2000; t++) {
      const uint8_t digit = switch_frame(SwitchAnimation::SLOT_MACHINE, FROM, t)[tube];
      if (digit == last)
        continue;
      ASSERT_EQ(digit, (last + 1) % 10) << tube << " at " << t;
      durations.push_back(t - start);
      last = digit;
      start = t;
    }
    EXPECT_EQ(start, stop);
    EXPECT_EQ(last, FROM[tube]);
    ASSERT_GT(durations.size(), 17);
    EXPECT_EQ(std::vector<uint32_t>(durations.end() - 8, durations.end()),
              (std::vector<uint32_t>{30, 40, 50, 60, 80, 110, 150, 200}));
    // the first one is cut off by the start
    for (size_t i = 1; i < durations.size() - 7; i++)
      EXPECT_EQ(durations[i], 30);
  }
}

TEST(SwitchAnimation, EverythingHasAppearedAtTheEnd) {
  for (int i = 0; i < 11; i++) {
    const auto animation = static_cast<SwitchAnimation>(i);
    for (uint32_t tube = 0; tube < TUBE_COUNT; tube++)
      EXPECT_LE(tube_start(animation, tube) + appear_duration(animation), switch_duration(animation)) << i;
    for (uint32_t dot = 0; dot < DOT_COUNT; dot++)
      EXPECT_LE(dot_start(animation, dot) + appear_duration(animation), switch_duration(animation)) << i;
  }
}

TEST(SwitchAnimation, DigitsFadeInWhenTheyAppear) {
  auto level = [](uint32_t elapsed, bool fade) { return appear_level(SwitchAnimation::CENTER, 600, elapsed, fade); };
  for (bool fade : {false, true})
    EXPECT_EQ(level(599, fade), 0.0f);
  EXPECT_EQ(level(600, false), 1.0f);
  EXPECT_EQ(level(600, true), 0.0f);
  EXPECT_EQ(level(750, true), 0.5f);
  EXPECT_EQ(level(900, true), 1.0f);
  // all together
  for (auto animation : {SwitchAnimation::COUNT, SwitchAnimation::FLIP_SEQUENCE, SwitchAnimation::SLOT_MACHINE}) {
    for (uint32_t tube = 0; tube < TUBE_COUNT; tube++)
      EXPECT_EQ(appear_level(animation, tube_start(animation, tube), 150, true), 0.5f);
    EXPECT_EQ(appear_level(animation, dot_start(animation, 1), 150, true), 0.5f);
  }
  EXPECT_EQ(appear_level(SwitchAnimation::NONE, 0, 0, true), 1.0f);
}

TEST(SwitchAnimation, FlickersUntilItIsStable) {
  constexpr auto FLICKER = SwitchAnimation::FLICKER;
  for (uint32_t animation_seed = 0; animation_seed < 200; animation_seed++) {
    for (uint32_t light = 0; light < TUBE_COUNT + DOT_COUNT; light++) {
      const uint32_t seed = light_seed(animation_seed, light);
      const uint32_t start = light < TUBE_COUNT ? tube_start(FLICKER, light, animation_seed)
                                                : dot_start(FLICKER, light - TUBE_COUNT, animation_seed);
      ASSERT_LE(start + appear_duration(FLICKER), switch_duration(FLICKER));
      ASSERT_EQ(appear_level(FLICKER, start, start - 1, false, seed), start == 0 ? 1.0f : 0.0f);
      int lit = 0, changed = 0;
      float last = 0.0f;
      for (uint32_t t = 0; t < 700; t++) {
        const float level = appear_level(FLICKER, start, start + t, false, seed);
        ASSERT_TRUE(level == 0.0f || level == 1.0f);
        changed += level != last;
        last = level;
        lit += level > 0.0f;
        const float faded = appear_level(FLICKER, start, start + t, true, seed);
        ASSERT_EQ(faded > 0.0f, level > 0.0f);
        ASSERT_LE(faded, 1.0f);
      }
      EXPECT_GE(changed, 3) << animation_seed << " " << light;
      EXPECT_GT(lit, 200) << animation_seed << " " << light;
      EXPECT_LT(lit, 670) << animation_seed << " " << light;
      EXPECT_EQ(appear_level(FLICKER, start, start + 700, true, seed), 1.0f);
    }
  }
}

TEST(SwitchAnimation, AllEndWithTheDigitsAndStayDarkWithoutTheTime) {
  for (int i = 0; i < 11; i++) {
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
