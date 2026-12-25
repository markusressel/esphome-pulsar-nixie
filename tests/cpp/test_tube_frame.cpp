// The driver against simulated shift registers
#include <cmath>
#include <map>
#include <random>
#include <vector>

#include <gtest/gtest.h>

#include "tube_frame.h"

using namespace esphome::nixie_tubes;

constexpr int DATA = 0, CLOCK = 1, LATCH = 2;
constexpr LitTimes FULL{SLOT_US, SLOT_US, SLOT_US, SLOT_US, SLOT_US, SLOT_US};
constexpr Digits DIGITS{1, 2, 3, 4, 5, 9};
// the words of the original firmware: digit | tube << 10
const std::vector<uint16_t> WORDS{0x0402, 0x0804, 0x1008, 0x2010, 0x4020, 0x8200};

/// Two 74HC595 in a row: shift on the rising clock edge, show on the rising latch edge.
struct Registers {
  std::map<int, bool> pins;
  uint16_t shift{0xFFFF};
  uint16_t output{0xFFFF};

  void set(int pin, bool level) {
    const bool rising = level && !pins[pin];
    pins[pin] = level;
    if (rising && pin == CLOCK)
      shift = static_cast<uint16_t>(shift << 1 | (pins[DATA] ? 1 : 0));
    if (rising && pin == LATCH)
      output = shift;
  }
  uint16_t show(uint16_t word) {
    shift_out(word, [this](int pin, bool level) { set(pin, level); }, DATA, CLOCK, LATCH);
    return output;
  }
};

struct Trace {
  std::vector<uint16_t> words, durations;
};

Trace run(const Digits &digits, const LitTimes &lit_us, int steps) {
  Registers registers;
  Multiplexer multiplexer;
  Trace result;
  for (int i = 0; i < steps; i++) {
    const Step step = multiplexer.next(digits, lit_us);
    result.words.push_back(registers.show(step.word));
    result.durations.push_back(step.duration_us);
  }
  return result;
}

TEST(TubeWord, IsDarkForInvalidValues) {
  EXPECT_EQ(tube_word(0, 1), 0x0402);
  EXPECT_EQ(tube_word(0, BLANK), 0);
  EXPECT_EQ(tube_word(0, 255), 0);
  EXPECT_EQ(tube_word(TUBE_COUNT, 1), 0);
}

TEST(Multiplexer, ShowsTheWordsOfTheOriginalFirmware) {
  const Trace full = run(DIGITS, FULL, 6);
  EXPECT_EQ(full.words, WORDS);
  EXPECT_EQ(full.durations, std::vector<uint16_t>(6, SLOT_US));
}

TEST(Multiplexer, DimsWithADarkRestOfTheSlot) {
  LitTimes lit_us;
  lit_us.fill(300);
  const Trace dimmed = run(DIGITS, lit_us, 12);
  for (int i = 0; i < 12; i++) {
    EXPECT_EQ(dimmed.words[i], i % 2 == 0 ? WORDS[i / 2] : 0);
    EXPECT_EQ(dimmed.durations[i], i % 2 == 0 ? 300 : 700);
  }
}

TEST(Multiplexer, GivesEachTubeItsOwnBrightnessInSlotsOfTheSameLength) {
  // the third tube is off, the last value is too long
  const Trace mixed = run(DIGITS, {SLOT_US, 400, 0, SLOT_US, 900, 2000}, 8);
  EXPECT_EQ(mixed.words, (std::vector<uint16_t>{WORDS[0], WORDS[1], 0, 0, WORDS[3], WORDS[4], 0, WORDS[5]}));
  EXPECT_EQ(mixed.durations, (std::vector<uint16_t>{SLOT_US, 400, 600, SLOT_US, SLOT_US, 900, 100, SLOT_US}));
}

TEST(Multiplexer, LightsASingleTubeWithoutAPause) {
  Multiplexer multiplexer;
  for (int i = 0; i < 20; i++) {
    const Step step = multiplexer.next(DIGITS, LitTimes{}, 2);
    EXPECT_EQ(step.word, WORDS[2]);
    EXPECT_EQ(step.duration_us, SLOT_US);
  }
}

TEST(Multiplexer, ShowsTheOldAndThenTheNewDigit) {
  Multiplexer multiplexer;
  // the last ones are too short or too long: the main loop has changed only a part of the values
  const LitTimes lit_us{300, 0, 600, 0, 950, 700}, old_us{500, 400, 400, 990, 10, 290};
  const Digits old_digits{8, 8, 8, 8, 8, BLANK};
  std::vector<uint16_t> words, durations;
  for (int i = 0; i < 12; i++) {
    const Step step = multiplexer.next(DIGITS, lit_us, TUBE_COUNT, old_digits, old_us);
    words.push_back(step.word);
    durations.push_back(step.duration_us);
  }
  EXPECT_EQ(words, (std::vector<uint16_t>{0x0500, WORDS[0], 0, 0x0900, 0, 0x1100, WORDS[2], 0x2100, WORDS[4], 0, 0, WORDS[5]}));
  EXPECT_EQ(durations, (std::vector<uint16_t>{500, 300, 200, 400, 600, 400, 600, SLOT_US, 950, 50, 300, 700}));
}

TEST(Multiplexer, NeverLightsTwoTubesOrDigits) {
  std::mt19937 random(1);
  Registers registers;
  Multiplexer multiplexer;
  for (int i = 0; i < 100000; i++) {
    Digits digits, old_digits;
    LitTimes lit_us, old_us;
    for (int tube = 0; tube < TUBE_COUNT; tube++) {
      digits[tube] = random() % 256;
      lit_us[tube] = random() % 1200;
      old_digits[tube] = random() % 256;
      old_us[tube] = random() % 1200;
    }
    const Step step = multiplexer.next(digits, lit_us, random() % 12, old_digits, old_us);
    const uint16_t output = registers.show(step.word);
    const int lit_digits = __builtin_popcount(output & 0x03FF), lit_tubes = __builtin_popcount(output >> 10);
    ASSERT_EQ(lit_digits, lit_tubes);
    ASSERT_LE(lit_tubes, 1);
    ASSERT_GT(step.duration_us, 0);
    ASSERT_LE(step.duration_us, SLOT_US);
  }
}

TEST(LitTime, GoesFromTheShortestPulseToTheWholeSlot) {
  for (float off : {0.0f, -1.0f, std::nanf("")})
    EXPECT_EQ(lit_time(off), 0);
  EXPECT_EQ(lit_time(0.0001f), MIN_LIT_US);
  EXPECT_EQ(lit_time(0.5f), 550);
  EXPECT_EQ(lit_time(1.0f), SLOT_US);
  EXPECT_EQ(lit_time(2.0f), SLOT_US);
  for (int i = 1; i <= 1000; i++) {
    const uint16_t lit = lit_time(i / 1000.0f);
    EXPECT_GE(lit, lit_time((i - 1) / 1000.0f));
    EXPECT_TRUE(lit == SLOT_US || lit <= SLOT_US - MIN_DARK_US) << lit;
  }
}

TEST(LitTime, ScalesASingleTube) {
  EXPECT_EQ(scaled_lit_time(0, 1.0f), 0);
  EXPECT_EQ(scaled_lit_time(600, 1.0f), 600);
  EXPECT_EQ(scaled_lit_time(600, 0.5f), 300);
  EXPECT_EQ(scaled_lit_time(SLOT_US, 0.9f), 900);
  // never dark, never too short a pause
  for (float scale : {0.1f, 0.0f, -1.0f, std::nanf("")})
    EXPECT_EQ(scaled_lit_time(600, scale), MIN_LIT_US);
  EXPECT_EQ(scaled_lit_time(SLOT_US, 0.99f), SLOT_US);
  // not brighter than in the fade it is part of
  EXPECT_EQ(scaled_lit_time(40, 0.5f), 40);
}

TEST(LitTime, FadesEvenlyToTheShortestPulse) {
  for (uint16_t lit_us : {100, 109, 300, 1000}) {
    EXPECT_EQ(fade_lit_time(lit_us, 1.0f, 30), lit_us);
    EXPECT_EQ(fade_lit_time(lit_us, 0.0001f, 30), 30);
    // the same step for the eye everywhere, up to the rounding
    const float step = (std::sqrt(static_cast<float>(lit_us)) - std::sqrt(30.0f)) / 20;
    for (int i = 2; i <= 19; i++) {
      const float seen = std::sqrt(static_cast<float>(fade_lit_time(lit_us, i / 20.0f, 30)));
      EXPECT_NEAR(seen - std::sqrt(static_cast<float>(fade_lit_time(lit_us, (i - 1) / 20.0f, 30))), step, 0.1f) << lit_us;
    }
  }
  for (float dark : {0.0f, -1.0f, std::nanf("")})
    EXPECT_EQ(fade_lit_time(SLOT_US, dark, 30), 0);
  EXPECT_EQ(fade_lit_time(0, 0.5f, 30), 0);
  EXPECT_EQ(fade_lit_time(25, 0.5f, 30), 25);
  // no pause that is too short
  EXPECT_EQ(fade_lit_time(SLOT_US, 0.995f, 30), SLOT_US);
}

TEST(LitTime, IsSplitInACrossfadeWithoutShortPulses) {
  constexpr uint16_t min_us = 30;
  for (uint16_t lit_us : {0, 30, 59, 60, 100, 150, 550, 980, 1000}) {
    uint16_t last = 0;
    for (int i = 0; i <= 100; i++) {
      const uint16_t part = crossfade_lit_time(lit_us, i / 100.0f, min_us), rest = lit_us - part;
      ASSERT_LE(part, lit_us);
      ASSERT_GE(part, last);
      ASSERT_TRUE(part == 0 || part >= min_us) << part;
      ASSERT_TRUE(rest == 0 || rest >= min_us) << rest;
      last = part;
    }
    EXPECT_EQ(crossfade_lit_time(lit_us, 0.0f, min_us), 0);
    EXPECT_EQ(last, lit_us);
  }
}

TEST(LitTime, IsDimmedForAMoment) {
  EXPECT_EQ(dimmed_lit_time(500, 1.0f, 30), 500);
  EXPECT_EQ(dimmed_lit_time(500, 2.0f, 30), 500);
  EXPECT_EQ(dimmed_lit_time(500, 0.3f, 30), 150);
  EXPECT_EQ(dimmed_lit_time(500, 0.0f, 30), 0);
  // not below the shortest pulse, and not brighter than before
  EXPECT_EQ(dimmed_lit_time(100, 0.1f, 30), 30);
  EXPECT_EQ(dimmed_lit_time(25, 0.1f, 30), 25);
  // no pause that is too short
  EXPECT_EQ(dimmed_lit_time(SLOT_US, 0.99f, 30), SLOT_US);
  EXPECT_EQ(dimmed_lit_time(SLOT_US, 0.98f, 30), 980);
}
