#include <algorithm>
#include <set>
#include <vector>

#include <gtest/gtest.h>

#include "loop_clock.h"

using namespace esphome::nixie_tubes;

constexpr uint8_t _ = BLANK;
constexpr Digits FROM{1, 2, 3, 4, 5, 6}, TO{1, 2, 3, 4, 6, 7}, ALL_NEW{2, 3, 4, 5, 6, 7};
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

TEST(Effect, FlipStaggeredOverlaps) {
  auto frame = [](bool every_tube, uint32_t elapsed) {
    Digits out;
    effect_frame(Effect::FLIP_STAGGERED, every_tube, FROM, TO, elapsed, out);
    return out;
  };
  // the next one starts 80 ms later, and each one takes 200 ms
  EXPECT_EQ(frame(false, 0), (Digits{1, 2, 3, 4, 0, 6}));
  EXPECT_EQ(frame(false, 79), (Digits{1, 2, 3, 4, 3, 6}));
  EXPECT_EQ(frame(false, 80), (Digits{1, 2, 3, 4, 4, 0}));
  EXPECT_EQ(frame(false, 200), (Digits{1, 2, 3, 4, 6, 6}));
  EXPECT_EQ(frame(true, 199), (Digits{9, 5, 1, 4, 5, 6}));
  EXPECT_EQ(play(Effect::FLIP_STAGGERED, false).duration, 280);
  EXPECT_EQ(play(Effect::FLIP_STAGGERED, true).duration, 600);
  EXPECT_EQ(changed_digits_duration(Effect::FLIP_STAGGERED, FROM, FROM), 0);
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
  auto levels = [](bool every_tube, uint32_t elapsed) { return effect_fading(Effect::FADE, FROM, every_tube ? ALL_NEW : TO, elapsed).levels; };
  EXPECT_EQ(levels(false, 0), (Levels{1, 1, 1, 1, 1, 1}));
  EXPECT_EQ(levels(false, 100), (Levels{1, 1, 1, 1, 0.5f, 0.5f}));
  EXPECT_EQ(levels(false, 200), (Levels{1, 1, 1, 1, 0, 0}));
  EXPECT_EQ(levels(true, 300), (Levels{0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f}));
  EXPECT_EQ(levels(true, 400), (Levels{1, 1, 1, 1, 1, 1}));
}

TEST(Effect, CrossfadeOnlyBlendsTheChangedDigits) {
  const Fading fading = effect_fading(Effect::CROSSFADE, FROM, TO, 100);
  EXPECT_EQ(fading.old_digits, (Digits{_, _, _, _, 5, 6}));
  EXPECT_EQ(fading.levels, Fading{}.levels);
  EXPECT_EQ(fading.shares, (std::array<float, TUBE_COUNT>{1, 1, 1, 1, 0.25f, 0.25f}));
  EXPECT_EQ(effect_fading(Effect::CROSSFADE, FROM, TO, 400).shares, Fading{}.shares);
}

TEST(Effect, DigitsAreDarkerWhileTheyFlip) {
  using Levels = std::array<float, TUBE_COUNT>;
  constexpr float F = FLIP_LEVEL;
  EXPECT_EQ(effect_fading(Effect::FLIP_ALL, FROM, TO, 499).levels, (Levels{1, 1, 1, 1, F, F}));
  EXPECT_EQ(effect_fading(Effect::FLIP_ALL, FROM, ALL_NEW, 499).levels, (Levels{F, F, F, F, F, F}));
  EXPECT_EQ(effect_fading(Effect::FLIP_ALL, FROM, ALL_NEW, 500).levels, Fading{}.levels);
  EXPECT_EQ(effect_fading(Effect::FLIP_SEQUENCE, FROM, TO, 150).levels, (Levels{1, 1, 1, 1, 1, F}));
  EXPECT_EQ(effect_fading(Effect::FLIP_SEQUENCE, FROM, ALL_NEW, 150).levels, (Levels{1, F, 1, 1, 1, 1}));
  EXPECT_EQ(effect_fading(Effect::FLIP_STAGGERED, FROM, ALL_NEW, 200).levels, (Levels{1, F, F, 1, 1, 1}));
  EXPECT_EQ(effect_fading(Effect::SHIFT_LEFT, FROM, ALL_NEW, 150).levels, Fading{}.levels);
}

TEST(Effect, NewDigitsGlow) {
  EXPECT_EQ(play(Effect::GLOW, false).pictures, (std::vector<Digits>{TO}));
  const Fading fading = effect_fading(Effect::GLOW, FROM, TO, 200);
  EXPECT_EQ(fading.glow, (std::array<float, TUBE_COUNT>{0.0f, 0.0f, 0.0f, 0.0f, 0.25f, 0.25f}));
  // nothing appears
  EXPECT_EQ(effect_fading(Effect::GLOW, FROM, {1, 2, 3, 4, 5, _}, 0).glow[5], 0.0f);
}

/// A picture with everything that a digit effect can do to it
static TubePicture busy_picture() {
  TubePicture out{TO, effect_fading(Effect::CROSSFADE, FROM, TO, 100)};
  out.fading.levels[5] = 0.5f;
  out.fading.glow[4] = 0.5f;
  return out;
}

TEST(TransitionPicture, MovesBothPicturesWithTheirOwnEffects) {
  TubePicture out;
  EXPECT_FALSE(transition_picture(Effect::SHIFT_LEFT, 50, 0, busy_picture(), {FROM, {}}, out));
  EXPECT_EQ(out.digits, (Digits{2, 3, 4, 6, 7, _}));
  EXPECT_EQ(out.fading.old_digits[4], 6);
  EXPECT_EQ(out.fading.shares, (std::array<float, TUBE_COUNT>{1, 1, 1, 0.25f, 0.25f, 1}));
  EXPECT_EQ(out.fading.levels, (std::array<float, TUBE_COUNT>{1, 1, 1, 1, 0.5f, 1}));
  EXPECT_EQ(out.fading.glow, (std::array<float, TUBE_COUNT>{0.0f, 0.0f, 0.0f, 0.5f, 0.0f, 0.0f}));

  EXPECT_FALSE(transition_picture(Effect::SHIFT_RIGHT, 150, 0, {FROM, {}}, busy_picture(), out));
  EXPECT_EQ(out.digits, (Digits{7, _, 1, 2, 3, 4}));
  EXPECT_EQ(out.fading.old_digits[0], 6);
  EXPECT_EQ(out.fading.shares, (std::array<float, TUBE_COUNT>{0.25f, 1, 1, 1, 1, 1}));
  EXPECT_EQ(out.fading.levels, (std::array<float, TUBE_COUNT>{0.5f, 1, 1, 1, 1, 1}));
}

TEST(TransitionPicture, EachTubeChangesWhenTheEffectHasPassed) {
  TubePicture old_picture{{9, 9, 9, 9, 9, 9}, {}}, new_picture{TO, {}}, out;
  old_picture.fading.levels[1] = old_picture.fading.levels[5] = new_picture.fading.levels[0] = 0.5f;
  EXPECT_FALSE(transition_picture(Effect::FLIP_SEQUENCE, 130, 0, old_picture, new_picture, out));
  EXPECT_EQ(out.digits, (Digits{1, 3, 9, 9, 9, 9}));
  EXPECT_EQ(out.fading.levels, (std::array<float, TUBE_COUNT>{0.5f, FLIP_LEVEL, 1, 1, 1, 0.5f}));

  EXPECT_FALSE(transition_picture(Effect::FADE, 100, 0, old_picture, new_picture, out));
  EXPECT_EQ(out.digits, all_tubes(9));
  EXPECT_EQ(out.fading.levels, (std::array<float, TUBE_COUNT>{0.5f, 0.25f, 0.5f, 0.5f, 0.5f, 0.25f}));
  EXPECT_FALSE(transition_picture(Effect::FADE, 300, 0, old_picture, new_picture, out));
  EXPECT_EQ(out.digits, TO);
  EXPECT_EQ(out.fading.levels, (std::array<float, TUBE_COUNT>{0.25f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f}));
}

TEST(TransitionPicture, CrossfadeBlendsTheBrighterDigits) {
  // the last two tubes blend from 5 and 6 to 6 and 7, but the old digits are still brighter
  TubePicture old_picture = busy_picture(), new_picture{{1, 2, 3, 0, 5, _}, {}}, out;
  EXPECT_FALSE(transition_picture(Effect::CROSSFADE, 100, 0, old_picture, new_picture, out));
  EXPECT_EQ(out.digits, new_picture.digits);
  EXPECT_EQ(out.fading.old_digits, (Digits{_, _, _, 4, _, 6}));
  EXPECT_EQ(out.fading.shares, (std::array<float, TUBE_COUNT>{1, 1, 1, 0.25f, 1, 0.25f}));
  EXPECT_FLOAT_EQ(out.fading.levels[5], 0.5f * 0.75f + 0.25f);
  // the same picture stays as it is
  EXPECT_FALSE(transition_picture(Effect::CROSSFADE, 100, 0, old_picture, old_picture, out));
  EXPECT_EQ(out.digits, old_picture.digits);
  EXPECT_EQ(out.fading.old_digits, old_picture.fading.old_digits);
  EXPECT_EQ(out.fading.shares, old_picture.fading.shares);
}

TEST(TransitionPicture, NewDigitsGlow) {
  TubePicture out;
  EXPECT_FALSE(transition_picture(Effect::GLOW, 200, 0, {FROM, {}}, {{1, 2, 3, 4, _, _}, {}}, out));
  EXPECT_EQ(out.digits, (Digits{1, 2, 3, 4, _, _}));
  EXPECT_EQ(out.fading.glow, (std::array<float, TUBE_COUNT>{0.25f, 0.25f, 0.25f, 0.25f, 0.0f, 0.0f}));
}

TEST(TransitionPicture, EndsWithTheNewPicture) {
  for (int i = 0; i < EFFECT_COUNT; i++) {
    const auto effect = static_cast<Effect>(i);
    TubePicture out;
    EXPECT_TRUE(transition_picture(effect, effect_duration(effect), 0, {FROM, {}}, {TO, {}}, out)) << i;
    EXPECT_EQ(out.digits, TO);
    for (const uint8_t dot : {0, 1}) {
      const DotTransition change = transition_dot(effect, effect_duration(effect), 0, dot);
      EXPECT_EQ(change.dot, dot);
      EXPECT_EQ(change.old_level, 0.0f);
      EXPECT_EQ(change.new_level, 1.0f);
    }
  }
}

/// These depend on the digits
TEST(TransitionPicture, SomeEffectsAreOnlyForDigits) {
  for (const Effect effect : {Effect::CATHODE_ORDER, Effect::ODOMETER}) {
    TubePicture out;
    EXPECT_TRUE(transition_picture(effect, 0, 0, {FROM, {}}, {TO, {}}, out));
    EXPECT_EQ(out.digits, TO);
  }
}

/// What the dot shows, every time it changes: "o0" is the old dot 0, "n1" the new dot 1, "-" is dark
static std::vector<std::string> play_dot(Effect effect, uint8_t dot, uint32_t seed = 0) {
  std::vector<std::string> out;
  for (uint32_t t = 0; t <= effect_duration(effect); t += 10) {
    const DotTransition change = transition_dot(effect, t, seed, dot);
    const std::string now = (change.old_level > 0 ? "o" + std::to_string(change.dot) : "") + (change.new_level > 0 ? "n" + std::to_string(change.dot) : "");
    const std::string light = (now.empty() ? "-" : now);
    if (out.empty() || out.back().substr(0, out.back().find('@')) != light)
      out.push_back(light + "@" + std::to_string(t));
  }
  return out;
}
using Lights = std::vector<std::string>;

TEST(TransitionDot, MovesWithTheDigits) {
  EXPECT_EQ(play_dot(Effect::SHIFT_LEFT, 0), (Lights{"-@0", "o1@100", "-@200", "n0@600"}));
  EXPECT_EQ(play_dot(Effect::SHIFT_LEFT, 1), (Lights{"-@0", "n0@400", "-@500", "n1@600"}));
  EXPECT_EQ(play_dot(Effect::SHIFT_RIGHT, 0), (Lights{"-@0", "n1@400", "-@500", "n0@600"}));
  EXPECT_EQ(play_dot(Effect::SHIFT_RIGHT, 1), (Lights{"-@0", "o0@100", "-@200", "n1@600"}));
  // until its right digit leaves, and from when its left digit has come
  EXPECT_EQ(play_dot(Effect::RUBBER_BAND, 0), (Lights{"o0@0", "-@120", "n0@800"}));
  EXPECT_EQ(play_dot(Effect::RUBBER_BAND, 1), (Lights{"o1@0", "-@40", "n1@720"}));
}

TEST(TransitionDot, ChangesWhenTheEffectHasPassedBothTubes) {
  EXPECT_EQ(play_dot(Effect::FLIP_ALL, 0), (Lights{"o0@0", "n0@500"}));
  EXPECT_EQ(play_dot(Effect::FLIP_SEQUENCE, 0), (Lights{"o0@0", "n0@300"}));
  EXPECT_EQ(play_dot(Effect::FLIP_SEQUENCE, 1), (Lights{"o1@0", "n1@500"}));
  EXPECT_EQ(play_dot(Effect::FLIP_STAGGERED, 1), (Lights{"o1@0", "n1@520"}));
  EXPECT_EQ(play_dot(Effect::GLOW, 1), (Lights{"n1@0"}));
  for (uint32_t seed = 0; seed < 20; seed++)
    EXPECT_EQ(play_dot(Effect::DECODE, 0, seed), (Lights{"o0@0", "n0@" + std::to_string(std::max(decode_lock(seed, 1), decode_lock(seed, 2)))}));
}

TEST(TransitionDot, FadesWithTheDigits) {
  for (const auto &[elapsed, old_level, new_level] : {std::tuple{100U, 0.5f, 0.0f}, {300U, 0.0f, 0.5f}}) {
    const DotTransition change = transition_dot(Effect::FADE, elapsed, 0, 1);
    EXPECT_FLOAT_EQ(change.old_level, old_level);
    EXPECT_FLOAT_EQ(change.new_level, new_level);
  }
  const DotTransition change = transition_dot(Effect::CROSSFADE, 100, 0, 1);
  EXPECT_FLOAT_EQ(change.old_level, 0.75f);
  EXPECT_FLOAT_EQ(change.new_level, 0.25f);
}

TEST(Effect, DurationMatchesThePictures) {
  for (int i = 0; i < EFFECT_COUNT; i++) {
    const auto effect = static_cast<Effect>(i);
    // these two depend on the digits
    const bool only_changes = effect == Effect::CATHODE_ORDER || effect == Effect::ODOMETER;
    EXPECT_EQ(only_changes ? changed_digits_duration(effect, FROM, TO) : effect_duration(effect), play(effect, true).duration) << i;
  }
}

TEST(Effect, CathodeOrderGoesThroughTheDepthOfTheTube) {
  auto frame = [](const Digits &from, const Digits &to, uint32_t elapsed) {
    Digits out;
    EXPECT_EQ(effect_frame(Effect::CATHODE_ORDER, false, from, to, elapsed, out),
              elapsed >= changed_digits_duration(Effect::CATHODE_ORDER, from, to));
    return out;
  };
  // from the front to the back: 6 5 2 4 8 0 3 7 9 1
  constexpr Digits OLD{1, 9, 5, 9, _, 2}, NEW{2, 0, 6, 9, 7, _};
  // from 2 to the back is the longest way, with seven digits in between
  EXPECT_EQ(changed_digits_duration(Effect::CATHODE_ORDER, OLD, NEW), 350);
  EXPECT_EQ(frame(OLD, NEW, 0), (Digits{1, 9, 5, 9, _, 4}));
  EXPECT_EQ(frame(OLD, NEW, 49), (Digits{1, 9, 5, 9, _, 4}));
  EXPECT_EQ(frame(OLD, NEW, 50), (Digits{9, 9, 5, 9, _, 8}));
  EXPECT_EQ(frame(OLD, NEW, 100), (Digits{7, 9, 5, 9, _, 0}));
  EXPECT_EQ(frame(OLD, NEW, 250), (Digits{8, 7, 5, 9, 1, 9}));
  // all of them get there together
  EXPECT_EQ(frame(OLD, NEW, 349), (Digits{4, 3, 5, 9, 9, 1}));
  EXPECT_EQ(frame(OLD, NEW, 350), NEW);
  // nothing between neighbours
  EXPECT_EQ(changed_digits_duration(Effect::CATHODE_ORDER, all_tubes(5), all_tubes(6)), 0);
  // the longest way there is
  EXPECT_EQ(changed_digits_duration(Effect::CATHODE_ORDER, all_tubes(_), all_tubes(6)), effect_duration(Effect::CATHODE_ORDER));
}

TEST(Effect, TheCathodeStackHasEveryDigit) {
  for (uint8_t digit = 0; digit <= 9; digit++)
    EXPECT_EQ(CATHODE_STACK[cathode_depth(digit)], digit);
  EXPECT_EQ(cathode_depth(_), 10);
}

TEST(Effect, OdometerSpinsWhereADigitCarries) {
  auto frame = [](const Digits &from, const Digits &to, uint32_t elapsed) {
    Digits out;
    EXPECT_EQ(effect_frame(Effect::ODOMETER, false, from, to, elapsed, out), elapsed >= changed_digits_duration(Effect::ODOMETER, from, to));
    return out;
  };
  constexpr Digits OLD{0, 9, 5, 9, 5, 9}, NEW{1, 0, 0, 0, 0, 0};
  EXPECT_EQ(changed_digits_duration(Effect::ODOMETER, OLD, NEW), 560);
  EXPECT_EQ(frame(OLD, NEW, 0), (Digits{1, 9, 5, 9, 5, 0}));
  EXPECT_EQ(frame(OLD, NEW, 40), (Digits{1, 9, 5, 9, 0, 1}));
  EXPECT_EQ(frame(OLD, NEW, 200), (Digits{1, 1, 2, 3, 4, 5}));
  EXPECT_EQ(frame(OLD, NEW, 399), (Digits{1, 5, 6, 7, 8, 9}));
  EXPECT_EQ(frame(OLD, NEW, 400), (Digits{1, 6, 7, 8, 9, 0}));
  EXPECT_EQ(frame(OLD, NEW, 559), (Digits{1, 9, 0, 0, 0, 0}));
  EXPECT_EQ(frame(OLD, NEW, 560), NEW);
  // a countdown goes the other way
  EXPECT_EQ(frame(NEW, OLD, 0), (Digits{0, 0, 0, 0, 0, 9}));
  EXPECT_EQ(frame(NEW, OLD, 200), (Digits{0, 8, 3, 6, 1, 4}));
  EXPECT_EQ(frame(NEW, OLD, 559), (Digits{0, 0, 5, 9, 5, 9}));
}

TEST(Effect, OdometerBlendsTheOtherDigits) {
  const Digits from{0, 9, 5, 9, _, 9}, to{1, 0, 0, _, 3, 0};
  // the last 400 of 480 ms
  ASSERT_EQ(changed_digits_duration(Effect::ODOMETER, from, to), 480);
  for (const auto &[elapsed, share] : {std::pair{0, 0.0f}, std::pair{80, 0.0f}, std::pair{180, 0.25f}, std::pair{280, 0.5f}}) {
    const Fading fading = effect_fading(Effect::ODOMETER, from, to, elapsed);
    EXPECT_EQ(fading.shares, (std::array<float, TUBE_COUNT>{share, 1, 1, share, share, 1})) << elapsed;
    EXPECT_EQ(fading.old_digits, (Digits{0, _, _, 9, _, _}));
    EXPECT_EQ(fading.levels, Fading{}.levels);
  }
  EXPECT_EQ(effect_fading(Effect::ODOMETER, from, to, 480).shares, Fading{}.shares);
  // without a digit that carries it is a crossfade
  EXPECT_EQ(changed_digits_duration(Effect::ODOMETER, {0, 9, 5, 9, 5, 1}, {0, 9, 5, 9, 5, 2}), 400);
  EXPECT_EQ(changed_digits_duration(Effect::ODOMETER, from, from), 0);
}

/// All seconds of a day. The parameter: whether they go up, like the clock, or down, like the timer.
class OdometerDay : public ::testing::TestWithParam<bool> {};
INSTANTIATE_TEST_SUITE_P(UpAndDown, OdometerDay, ::testing::Bool());

TEST_P(OdometerDay, SpinsOnlyTheDigitsThatCarry) {
  auto time = [](uint32_t s) { return digit_pairs(s / 3600, s / 60 % 60, s % 60); };
  const bool up = GetParam();
  std::array<uint32_t, TUBE_COUNT + 1> spins{};
  for (uint32_t s = 0; s < 86400; s++) {
    const uint32_t next = (s + 1) % 86400;
    const Digits from = time(up ? s : next), to = time(up ? next : s);
    uint32_t count = 0;
    for (uint8_t i = 0; i < TUBE_COUNT; i++)
      count += odometer_spins(from[i], to[i]);
    spins[count]++;
    const uint32_t duration = changed_digits_duration(Effect::ODOMETER, from, to);
    ASSERT_EQ(duration, 400 + (count > 1 ? (count - 1) * 40 : 0)) << s;
    ASSERT_LE(duration, effect_duration(Effect::ODOMETER));
    // the last digit only spins every ten seconds
    ASSERT_EQ(odometer_spins(from[5], to[5]), next % 10 == 0) << s;
    // the last pictures lead to the new digits
    Digits out;
    ASSERT_FALSE(effect_frame(Effect::ODOMETER, false, from, to, duration - 1, out));
    for (uint8_t i = 0, left = count; i < TUBE_COUNT; i++) {
      const bool last = odometer_spins(from[i], to[i]) && left-- == count;
      ASSERT_EQ(out[i], last ? (to[i] + (up ? 9 : 1)) % 10 : to[i]) << s;
    }
  }
  // 1 to 5 digits at the end of 10 s, a minute, 10 minutes, an hour, 10 hours, and all of them at midnight
  EXPECT_EQ(spins, (std::array<uint32_t, TUBE_COUNT + 1>{77760, 7200, 1296, 120, 21, 2, 1}));
}

TEST(Effect, DecodeLocksOneTubeAfterTheOther) {
  std::vector<uint32_t> first_tubes(TUBE_COUNT);
  for (uint32_t seed = 0; seed < 300; seed++) {
    std::vector<uint32_t> locks;
    for (uint32_t tube = 0; tube < TUBE_COUNT; tube++) {
      locks.push_back(decode_lock(seed, tube));
      first_tubes[tube] += locks.back() == 300;
    }
    std::sort(locks.begin(), locks.end());
    ASSERT_EQ(locks, (std::vector<uint32_t>{300, 420, 540, 660, 780, 900}));
  }
  // in no order that repeats
  for (const uint32_t count : first_tubes)
    EXPECT_GT(count, 25);
}

TEST(Effect, DecodeShowsRandomDigitsUntilThen) {
  std::array<uint32_t, 10> shown{};
  for (uint32_t seed = 0; seed < 200; seed++) {
    Digits last = all_tubes(_), out;
    for (uint32_t t = 0; t < 900; t += 10) {
      ASSERT_FALSE(effect_frame(Effect::DECODE, true, {1, 2, 3, 4, _, _}, {5, 6, 7, _, 8, _}, t, out, seed));
      ASSERT_EQ(out[5], _);
      for (uint8_t i = 0; i < 5; i++) {
        if (t >= decode_lock(seed, i)) {
          ASSERT_EQ(out[i], (Digits{5, 6, 7, _, 8, _})[i]);
          continue;
        }
        ASSERT_LE(out[i], 9);
        // another one every 50 ms
        ASSERT_EQ(out[i] != last[i], t % 50 == 0);
        shown[out[i]]++;
      }
      last = out;
    }
    ASSERT_TRUE(effect_frame(Effect::DECODE, true, FROM, TO, 900, out, seed));
    ASSERT_EQ(out, TO);
  }
  for (const uint32_t count : shown)
    EXPECT_NEAR(count, 200 * 5 * 60 / 10, 600);
}

TEST(TransitionPicture, DecodeLeavesDarkTubesAlone) {
  for (uint32_t t = 0; t < 900; t += 10) {
    TubePicture out;
    // the last tube is dark in both, the one before it only at the end
    EXPECT_FALSE(transition_picture(Effect::DECODE, t, 7, {{9, 9, 9, _, 9, _}, {}}, {{1, 2, 3, 4, _, _}, {}}, out));
    for (uint8_t i = 0; i < TUBE_COUNT; i++)
      EXPECT_EQ(out.digits[i], i == 5 ? _ : t < decode_lock(7, i) ? decode_digit(7, i, t) : i == 4 ? _ : i + 1);
  }
}

TEST(Effect, RubberBand) {
  const Pictures band = play(Effect::RUBBER_BAND, true);
  EXPECT_EQ(band.duration, 840);
  EXPECT_EQ(band.pictures,
            (std::vector<Digits>{{1, 2, 3, 4, 5, _}, {1, 2, 3, 4, _, 5}, {1, 2, 3, _, 4, _}, {1, 2, _, 3, _, 4}, {1, _, 2, _, 3, _},
                                 {_, 1, _, 2, _, 3}, {_, _, 1, _, 2, _}, {_, _, _, 1, _, 2}, {_, _, _, _, 1, _}, {_, _, _, _, _, 1},
                                 all_tubes(_), {7, _, _, _, _, _}, {_, 7, _, _, _, _}, {6, _, 7, _, _, _}, {_, 6, _, 7, _, _},
                                 {4, _, 6, _, 7, _}, {_, 4, _, 6, _, 7}, {3, _, 4, _, 6, 7}, {_, 3, _, 4, 6, 7}, {2, _, 3, 4, 6, 7},
                                 {_, 2, 3, 4, 6, 7}}));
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
  animation.show(FROM, Effect::NONE, START);
  EXPECT_EQ(animation.update(START), FROM);
  EXPECT_FALSE(animation.is_running());
  animation.show(FROM, Effect::FLIP_ALL, START);
  EXPECT_FALSE(animation.is_running());

  animation.show(TO, Effect::FLIP_ALL, START);
  EXPECT_EQ(animation.update(START + 270), (Digits{1, 2, 3, 4, 5, 5}));
  EXPECT_TRUE(animation.is_running());
  EXPECT_EQ(animation.update(START + 500), TO);
  EXPECT_FALSE(animation.is_running());
}

TEST(Animation, ANewTargetReplacesARunningEffect) {
  Animation animation;
  animation.show(FROM, Effect::FLIP_ALL, START);
  animation.show(TO, Effect::NONE, START + 10);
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

TEST(SwitchAnimation, FlipStaggered) {
  auto frame = [](uint32_t elapsed) { return switch_frame(SwitchAnimation::FLIP_STAGGERED, FROM, elapsed); };
  EXPECT_EQ(frame(299), FROM);
  EXPECT_EQ(frame(300), (Digits{0, 2, 3, 4, 5, 6}));
  EXPECT_EQ(frame(480), (Digits{9, 5, 1, 4, 5, 6}));
  EXPECT_EQ(frame(500), (Digits{1, 6, 2, 4, 5, 6}));
  EXPECT_EQ(frame(899), (Digits{1, 2, 3, 4, 5, 9}));
  EXPECT_EQ(switch_duration(SwitchAnimation::FLIP_STAGGERED), 900);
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
  EXPECT_EQ(frame(0), (Digits{2, 7, _, 9, 4, 4}));
  // the first one stops, the next one moves to its last digit but one
  EXPECT_EQ(frame(649), (Digits{0, 0, _, 9, 6, 5}));
  EXPECT_EQ(frame(650), (Digits{1, 1, _, 9, 6, 6}));
  EXPECT_EQ(frame(810), (Digits{1, 2, _, 1, 0, 1}));
  EXPECT_EQ(frame(1130), (Digits{1, 2, _, 4, 4, 7}));
  EXPECT_EQ(frame(1449), (Digits{1, 2, _, 4, 5, 9}));
  EXPECT_EQ(frame(1450), (Digits{1, 2, _, 4, 5, 0}));
}

TEST(SwitchAnimation, Decode) {
  auto frame = [](uint32_t elapsed) { return switch_frame(SwitchAnimation::DECODE, {1, 2, _, 4, 5, 0}, elapsed, 3); };
  for (uint32_t t = 0; t < 900; t++) {
    const Digits digits = frame(t);
    for (uint8_t i = 0; i < TUBE_COUNT; i++)
      ASSERT_EQ(digits[i], i == 2 ? _ : t < decode_lock(3, i) ? decode_digit(3, i, t) : (Digits{1, 2, _, 4, 5, 0})[i]);
  }
  EXPECT_EQ(frame(900), (Digits{1, 2, _, 4, 5, 0}));
}

TEST(SwitchAnimation, CathodeOrder) {
  auto frame = [](uint32_t elapsed) { return switch_frame(SwitchAnimation::CATHODE_ORDER, {1, 2, _, 4, 6, 0}, elapsed); };
  // from the back to the front: 1 9 7 3 0 8 4 2 5 6
  EXPECT_EQ(frame(0), (Digits{1, 1, _, 1, 1, 1}));
  EXPECT_EQ(frame(199), (Digits{1, 9, _, 9, 9, 9}));
  EXPECT_EQ(frame(400), (Digits{1, 0, _, 0, 0, 0}));
  EXPECT_EQ(frame(650), (Digits{1, 4, _, 4, 4, 0}));
  EXPECT_EQ(frame(899), (Digits{1, 2, _, 4, 5, 0}));
  EXPECT_EQ(frame(900), (Digits{1, 2, _, 4, 6, 0}));
}

TEST(SwitchAnimation, SlotMachineSlowsDownWithoutLeavingOutADigit) {
  for (uint32_t tube = 0; tube < TUBE_COUNT; tube++) {
    const uint32_t stop = 650 + tube * 160;
    std::vector<uint32_t> durations;
    uint8_t last = switch_frame(SwitchAnimation::SLOT_MACHINE, FROM, 0)[tube];
    uint32_t start = 0;
    for (uint32_t t = 1; t <= 1450; t++) {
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
    ASSERT_GT(durations.size(), 8);
    EXPECT_EQ(std::vector<uint32_t>(durations.end() - 7, durations.end()),
              (std::vector<uint32_t>{30, 40, 55, 75, 100, 130, 160}));
    // the first one is cut off by the start
    for (size_t i = 1; i < durations.size() - 6; i++)
      EXPECT_EQ(durations[i], 30);
  }
}

TEST(SwitchAnimation, EverythingHasAppearedAtTheEnd) {
  for (int i = 0; i < SWITCH_ANIMATION_COUNT; i++) {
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
  for (auto animation : {SwitchAnimation::COUNT, SwitchAnimation::FLIP_SEQUENCE, SwitchAnimation::FLIP_STAGGERED, SwitchAnimation::SLOT_MACHINE, SwitchAnimation::DECODE,
                         SwitchAnimation::CATHODE_ORDER}) {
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

TEST(SwitchAnimation, GlintsFlashInNoOrderAndGetBrightTogether) {
  constexpr auto GLINTS = SwitchAnimation::GLINTS;
  constexpr uint32_t LIGHTS = TUBE_COUNT + DOT_COUNT;
  std::set<std::vector<uint32_t>> orders;
  for (uint32_t seed = 0; seed < 200; seed++) {
    std::vector<uint32_t> starts;
    for (uint32_t light = 0; light < LIGHTS; light++)
      starts.push_back(light < TUBE_COUNT ? tube_start(GLINTS, light, seed) : dot_start(GLINTS, light - TUBE_COUNT, seed));
    orders.insert(starts);
    // one after the other, never two at once
    std::sort(starts.begin(), starts.end());
    for (uint32_t place = 0; place < LIGHTS; place++)
      ASSERT_EQ(starts[place], place * 120);
  }
  EXPECT_GT(orders.size(), 190u);

  for (uint32_t start = 0; start < LIGHTS * 120; start += 120) {
    SCOPED_TRACE(start);
    auto level = [start](uint32_t elapsed, bool fade = true) { return appear_level(GLINTS, start, elapsed, fade); };
    if (start > 0) {
      EXPECT_EQ(level(start - 1), 0.0f);
    }
    // the fade is only at the start
    EXPECT_EQ(level(start), 0.0f);
    EXPECT_EQ(level(start, false), 1.0f);
    EXPECT_EQ(level(start + 40), 0.5f);
    EXPECT_EQ(level(start + 80), 1.0f);
    for (uint32_t t = start + 80; t < 2100; t++) {
      ASSERT_EQ(level(t), level(t, false));
      ASSERT_LE(level(t), 1.0f);
      ASSERT_GE(level(t), 0.35f);
      // no jumps, also not at the end
      ASSERT_NEAR(level(t), level(t + 1), 0.003f) << t;
    }
    // the dim glow, and all of them together
    if (start + 680 <= 1400) {
      EXPECT_FLOAT_EQ(level(start + 680), 0.35f);
      EXPECT_FLOAT_EQ(level(1400), 0.35f);
    }
    EXPECT_FLOAT_EQ(level(1700), 0.675f);
    EXPECT_EQ(level(2000), 1.0f);
  }
}

TEST(SwitchAnimation, AllEndWithTheDigitsAndStayDarkWithoutTheTime) {
  for (int i = 0; i < SWITCH_ANIMATION_COUNT; i++) {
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
    for (const int at : {0, 10, 30, 59}) {
      int due = 0;
      for (int second = 0; second < 3600; second++) {
        if (!display_effect_due(option, second / 60, second % 60, at))
          continue;
        due++;
        EXPECT_TRUE(second % 60 == at || (option == 0 && second % 60 == (at + 30) % 60)) << option << " " << second;
      }
      EXPECT_EQ(due, per_hour[option]) << option << " " << at;
    }
  }
}

TEST(DisplayEffect, KnowsHowLongItIsUntilTheNextOne) {
  for (const uint8_t option : {0, 1}) {
    for (int at = 0; at < 60; at++) {
      for (int second = 0; second < 60; second++) {
        uint32_t left = 1;
        while (!display_effect_due(option, 0, (second + left) % 60, at))
          left++;
        ASSERT_EQ(seconds_to_display_effect(option, second, at), left) << second << " " << at;
      }
    }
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
