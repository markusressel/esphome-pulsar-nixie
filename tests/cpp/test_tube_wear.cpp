#include <gtest/gtest.h>

#include "tube_wear.h"

using namespace esphome::nixie_tubes;

constexpr uint32_t MINUTE = 60000;
constexpr double HOUR = 1.0 / 60;  // one minute in hours

Picture picture(const Digits &digits, uint16_t lit_us, uint8_t only_tube = TUBE_COUNT) {
  return {digits, {lit_us, lit_us, lit_us, lit_us, lit_us, lit_us}, only_tube};
}

/// Shows a picture for some minutes, in steps like the main loop
void show(TubeWear &wear, const Picture &picture, int minutes, uint32_t &now) {
  for (int i = 0; i < minutes * 60; i++)
    wear.update(picture, now += 1000);
}

TEST(TubeWear, CountsHoursAtFullBrightness) {
  TubeWear wear;
  uint32_t now = 0;
  Picture mixed = picture({1, 2, 3, 4, 5, BLANK}, SLOT_US);
  mixed.lit_us[1] = 250;
  mixed.lit_us[2] = 0;
  show(wear, mixed, 60, now);
  EXPECT_NEAR(wear.get_lit_hours(0), 1.0, 1e-9);
  EXPECT_NEAR(wear.get_lit_hours(1), 0.25, 1e-9);
  EXPECT_EQ(wear.get_lit_hours(2), 0.0);
  EXPECT_EQ(wear.get_lit_hours(5), 0.0);
}

TEST(TubeWear, ChangesTheStateOncePerMinute) {
  TubeWear wear;
  const Picture ones = picture(all_tubes(1), SLOT_US);
  // also when millis() overflows
  wear.set_state({});
  wear.update(ones, 0xFFFFFF00);
  wear.update(ones, 0xFFFFFF00 + MINUTE);
  const double before = wear.get_lit_hours(0);
  EXPECT_FALSE(wear.update(ones, 0xFFFFFF00 + MINUTE + 59999));
  EXPECT_EQ(wear.get_lit_hours(0), before);
  EXPECT_TRUE(wear.update(ones, 0xFFFFFF00 + 2 * MINUTE));
  EXPECT_NEAR(wear.get_lit_hours(0) - before, HOUR, 1e-9);
}

TEST(TubeWear, NeglectsTheDigitsThatAreNotLit) {
  TubeWear wear;
  uint32_t now = 0;
  show(wear, picture(all_tubes(1), SLOT_US), 120, now);
  EXPECT_EQ(wear.get_neglect_hours(3, 1), 0.0);
  EXPECT_NEAR(wear.get_neglect_hours(3, 0), 2.0, 1e-9);
  EXPECT_NEAR(wear.get_neglect_hours(3, 9), 2.0, 1e-9);
  EXPECT_NEAR(wear.get_neglect_hours(3), 2.0, 1e-9);

  // one minute makes up for an hour, but only for the lit digit
  show(wear, picture(all_tubes(0), SLOT_US), 1, now);
  EXPECT_NEAR(wear.get_neglect_hours(3, 0), 1.0, 1e-9);
  EXPECT_NEAR(wear.get_neglect_hours(3, 1), HOUR, 1e-9);
  show(wear, picture(all_tubes(0), SLOT_US), 5, now);
  EXPECT_EQ(wear.get_neglect_hours(3, 0), 0.0);
}

TEST(TubeWear, FindsTheMostNeglectedDigit) {
  TubeWear wear;
  uint32_t now = 0;
  EXPECT_EQ(wear.get_most_neglected().tube, 0);
  EXPECT_EQ(wear.get_most_neglected().digit, 0);
  show(wear, picture({0, 0, 0, 0, BLANK, 0}, SLOT_US), 10, now);
  WearState state = wear.get_state();
  state.neglect_hours[4][7] = 3.0;
  wear.set_state(state);
  EXPECT_EQ(wear.get_most_neglected_digit(0), 1);
  EXPECT_EQ(wear.get_most_neglected().tube, 4);
  EXPECT_EQ(wear.get_most_neglected().digit, 7);
  EXPECT_EQ(wear.get_neglect_hours(4), 3.0);
}

TEST(TubeWear, ASingleTubeWithoutMultiplexingWearsSixTimesAsFast) {
  TubeWear wear;
  uint32_t now = 0;
  show(wear, picture(all_tubes(7), SLOT_US, 2), 60, now);
  EXPECT_NEAR(wear.get_lit_hours(2), 6.0, 1e-9);
  EXPECT_EQ(wear.get_lit_hours(1), 0.0);
}

TEST(TubeWear, TheCleaningEffectCanBeChanged) {
  for (const float effect : {1.0f, 6.0f, 12.0f, 70.0f}) {
    SCOPED_TRACE(effect);
    TubeWear wear;
    WearState state;
    state.neglect_hours[2][7] = 100;
    wear.set_state(state);
    // the default is 6
    if (effect != DEFAULT_CLEANING_EFFECT)
      wear.set_cleaning_effect(effect);
    uint32_t now = 0;
    show(wear, picture(all_tubes(7), SLOT_US, 2), 1, now);
    EXPECT_NEAR(wear.get_neglect_hours(2, 7), 100 - effect, 1e-6);
    // the wear is the same
    EXPECT_NEAR(wear.get_lit_hours(2), 0.1, 1e-9);
  }
}

TEST(TubeWear, CountsTheWearOfEachDigit) {
  TubeWear wear;
  uint32_t now = 0;
  show(wear, picture({1, 2, 3, 4, 5, BLANK}, SLOT_US), 60, now);
  show(wear, picture(all_tubes(1), SLOT_US / 2), 60, now);
  EXPECT_NEAR(wear.get_lit_hours(0, 1), 1.5, 1e-3);
  EXPECT_NEAR(wear.get_lit_hours(1, 2), 1, 1e-9);
  EXPECT_NEAR(wear.get_lit_hours(1, 1), 0.5, 1e-3);
  EXPECT_DOUBLE_EQ(wear.get_lit_hours(1, 0), 0);
  EXPECT_NEAR(wear.get_lit_hours(5, 1), 0.5, 1e-3);
  // the digits add up to the tube
  for (uint8_t tube = 0; tube < TUBE_COUNT; tube++) {
    double sum = 0;
    for (uint8_t digit = 0; digit < 10; digit++)
      sum += wear.get_lit_hours(tube, digit);
    EXPECT_NEAR(sum, wear.get_lit_hours(tube), 1e-9);
  }

  TubeWear restarted;
  restarted.set_digit_state(wear.get_digit_state());
  EXPECT_NEAR(restarted.get_lit_hours(1, 2), 1, 1e-9);
}

TEST(TubeWear, CountsTheWearByTheCleaningSeparately) {
  TubeWear wear;
  uint32_t now = 0;
  show(wear, picture(all_tubes(1), SLOT_US), 60, now);
  for (uint8_t tube = 0; tube < TUBE_COUNT; tube++)
    EXPECT_DOUBLE_EQ(wear.get_cleaning_hours(tube), 0);

  Picture cleaning = picture(all_tubes(7), SLOT_US, 2);
  cleaning.cleaning = true;
  show(wear, cleaning, 10, now);
  show(wear, picture(all_tubes(1), SLOT_US), 60, now);

  EXPECT_NEAR(wear.get_cleaning_hours(2), 1, 1e-9);
  EXPECT_DOUBLE_EQ(wear.get_cleaning_hours(1), 0);
  // a part of the whole wear, which has not changed
  EXPECT_NEAR(wear.get_lit_hours(2), 3, 1e-9);
  EXPECT_NEAR(wear.get_lit_hours(1), 2, 1e-9);

  TubeWear restarted;
  restarted.set_cleaning_state(wear.get_cleaning_state());
  EXPECT_NEAR(restarted.get_cleaning_hours(2), 1, 1e-9);
}

TEST(TubeWear, CountsBothDigitsOfACrossfade) {
  TubeWear wear;
  uint32_t now = 0;
  Picture blend = picture(all_tubes(1), 700);
  blend.old_digits = {2, 2, 2, 2, 2, BLANK};
  blend.old_lit_us.fill(300);
  show(wear, blend, 60, now);
  EXPECT_NEAR(wear.get_lit_hours(0), 1.0, 1e-9);
  EXPECT_NEAR(wear.get_lit_hours(5), 0.7, 1e-9);
  EXPECT_EQ(wear.get_neglect_hours(0, 2), 0.0);
  EXPECT_NEAR(wear.get_neglect_hours(5, 2), 0.7, 1e-9);
}

TEST(DotWear, CountsHoursAtFullBrightness) {
  DotWear wear;
  wear.set_state({1.0, 0.0});
  // also when millis() overflows
  wear.update({0.0f, 0.0f}, 0U - 30 * MINUTE);
  wear.update({1.0f, 0.25f}, 30 * MINUTE);
  EXPECT_NEAR(wear.get_lit_hours(0), 2.0, 1e-9);
  EXPECT_NEAR(wear.get_lit_hours(1), 0.25, 1e-9);
  // dark
  wear.update({0.0f, 0.0f}, 90 * MINUTE);
  EXPECT_EQ(wear.get_state(), (DotHours{wear.get_lit_hours(0), wear.get_lit_hours(1)}));
  EXPECT_NEAR(wear.get_lit_hours(0), 2.0, 1e-9);
}
