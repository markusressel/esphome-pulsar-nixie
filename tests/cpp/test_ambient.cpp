#include <functional>
#include <vector>

#include "loop_clock.h"

using namespace esphome::nixie_tubes;

constexpr AmbientEffect WAVE = AmbientEffect::WAVE, GLINTS = AmbientEffect::GLINTS, GLITCH = AmbientEffect::GLITCH;
constexpr AmbientEffect ALL_AMBIENT[] = {WAVE, GLINTS, GLITCH};
using Lit = std::array<bool, TUBE_COUNT>;
constexpr Lit ALL_LIT{true, true, true, true, true, true};
// the milliseconds wrap around soon
constexpr uint32_t START = 0U - 500;
constexpr uint32_t MINUTE = 60000;

/// The levels of all tubes, from the start to the end of a run
static std::vector<std::array<float, TUBE_COUNT>> play(Ambient &ambient, AmbientEffect effect, const Lit &lit, float room, uint32_t start) {
  std::vector<std::array<float, TUBE_COUNT>> levels;
  ambient.set(effect, true, start);
  for (uint32_t now = start;; now++) {
    ambient.play(lit, room, now);
    if (!ambient.is_running())
      break;
    levels.emplace_back();
    for (uint8_t tube = 0; tube < TUBE_COUNT; tube++)
      levels.back()[tube] = ambient.get_level(tube, now);
  }
  ambient.set(effect, false, start);
  return levels;
}

TEST(Ambient, NothingHappensWithoutASwitch) {
  Ambient ambient;
  for (uint32_t t = 0; t < 10 * MINUTE; t += 100) {
    ambient.play(ALL_LIT, 5.0f, START + t);
    ASSERT_FALSE(ambient.is_running());
    ASSERT_EQ(ambient.get_level(0, START + t), 1.0f);
  }
}

TEST(Ambient, TheWaveRunsFromTheLeftToTheRight) {
  for (const auto &[room, peak] : {std::pair{5.0f, 2.0f}, std::pair{1.6f, 1.6f}, std::pair{1.0f, 1.0f}}) {
    Ambient ambient;
    const auto levels = play(ambient, WAVE, ALL_LIT, room, START);
    ASSERT_EQ(levels.size(), 1000);
    for (uint32_t tube = 0; tube < TUBE_COUNT; tube++) {
      const uint32_t start = tube * 120;
      EXPECT_FLOAT_EQ(levels[start + 100][tube], 0.4f);
      EXPECT_FLOAT_EQ(levels[start + 200][tube], 1.0f);
      EXPECT_FLOAT_EQ(levels[start + 300][tube], peak);
      for (uint32_t t = 0; t < levels.size(); t++) {
        if (t <= start || t >= start + 400) {
          ASSERT_EQ(levels[t][tube], 1.0f);
        }
        ASSERT_GE(levels[t][tube], 0.4f - 0.0001f);
        ASSERT_LE(levels[t][tube], peak + 0.0001f);
        // no jumps
        if (t > 0) {
          ASSERT_NEAR(levels[t][tube], levels[t - 1][tube], 0.05f);
        }
      }
    }
  }
}

TEST(Ambient, TheWaveRunsInAllDirections) {
  const std::pair<WaveDirection, std::array<uint32_t, TUBE_COUNT>> directions[] = {
      {WaveDirection::LEFT_TO_RIGHT, {0, 120, 240, 360, 480, 600}},
      {WaveDirection::RIGHT_TO_LEFT, {600, 480, 360, 240, 120, 0}},
      {WaveDirection::FROM_CENTER, {400, 200, 0, 0, 200, 400}},
      {WaveDirection::TO_CENTER, {0, 200, 400, 400, 200, 0}},
  };
  for (const auto &[direction, starts] : directions) {
    Ambient ambient;
    ambient.set_wave_direction(direction, START);
    const auto levels = play(ambient, WAVE, ALL_LIT, 2.0f, START);
    ASSERT_EQ(levels.size(), *std::max_element(starts.begin(), starts.end()) + 400);
    for (uint8_t tube = 0; tube < TUBE_COUNT; tube++) {
      for (uint32_t t = 0; t < levels.size(); t++) {
        if (t <= starts[tube] || t >= starts[tube] + 400) {
          ASSERT_EQ(levels[t][tube], 1.0f);
        }
      }
      EXPECT_FLOAT_EQ(levels[starts[tube] + 100][tube], 0.4f);
      EXPECT_FLOAT_EQ(levels[starts[tube] + 300][tube], 2.0f);
    }
  }
}

TEST(Ambient, ANewDirectionPlaysTheWaveOnce) {
  Ambient ambient;
  ambient.set_wave_direction(WaveDirection::LEFT_TO_RIGHT, START);
  EXPECT_FALSE(ambient.is_active());
  ambient.set_wave_direction(WaveDirection::TO_CENTER, START);
  ambient.play(ALL_LIT, 2.0f, START);
  EXPECT_TRUE(ambient.is_running());
  // the next one while it runs
  ambient.set_wave_direction(WaveDirection::RIGHT_TO_LEFT, START + 100);
  EXPECT_FALSE(ambient.is_running());
  ambient.play(ALL_LIT, 2.0f, START + 100);
  EXPECT_FLOAT_EQ(ambient.get_level(5, START + 200), 0.4f);
  ambient.play(ALL_LIT, 2.0f, START + 1100);
  EXPECT_FALSE(ambient.is_active());
}

TEST(Ambient, GlintsAreASparkleOverSomeTubes) {
  constexpr Lit LIT{true, true, true, true, false, true};
  Digits firsts{};
  std::array<uint32_t, TUBE_COUNT + 1> counts{};
  Ambient ambient;
  for (uint32_t i = 0; i < 500; i++) {
    const auto levels = play(ambient, GLINTS, LIT, 3.0f, START + i * 2000);
    std::vector<uint32_t> peaks;
    for (uint8_t tube = 0; tube < TUBE_COUNT; tube++) {
      uint32_t peak = 0;
      for (uint32_t t = 0; t < levels.size(); t++) {
        ASSERT_GE(levels[t][tube], 1.0f);
        ASSERT_LE(levels[t][tube], 2.0f);
        // soft
        if (t > 0) {
          ASSERT_NEAR(levels[t][tube], levels[t - 1][tube], 0.03f);
        }
        if (levels[t][tube] > levels[peak][tube])
          peak = t;
      }
      if (levels[peak][tube] == 1.0f)
        continue;
      ASSERT_TRUE(LIT[tube]);
      ASSERT_FLOAT_EQ(levels[peak][tube], 2.0f);
      ASSERT_EQ(levels[peak - 80][tube], 1.0f);
      // half of the way back is dimmer than half of the light
      ASSERT_NEAR(levels[peak + 300][tube], 1.25f, 0.001f);
      peaks.push_back(peak);
      firsts[tube] += peak == 80;
    }
    counts[peaks.size()]++;
    ASSERT_EQ(levels.size(), (peaks.size() - 1) * 120 + 680);
    // one after the other
    std::sort(peaks.begin(), peaks.end());
    for (size_t place = 0; place < peaks.size(); place++)
      ASSERT_EQ(peaks[place], 80 + place * 120);
  }
  for (size_t count = 0; count < counts.size(); count++)
    EXPECT_NEAR(counts[count], count >= 3 && count <= 5 ? 167 : 0, 50) << count;
  for (uint8_t tube = 0; tube < TUBE_COUNT; tube++)
    EXPECT_NEAR(firsts[tube], LIT[tube] ? 100 : 0, 40);
}

TEST(Ambient, GlintsAreDarkerWithoutRoomForMoreLight) {
  // some room, but not for twice as much
  for (const auto &[room, peak] : {std::pair{1.6f, 1.6f}, std::pair{1.49f, 0.3f}, std::pair{1.0f, 0.3f}}) {
    Ambient ambient;
    for (uint32_t i = 0; i < 50; i++) {
      const auto levels = play(ambient, GLINTS, ALL_LIT, room, i * 2000);
      for (const float level : levels[80])
        ASSERT_TRUE(level == 1.0f || std::abs(level - peak) < 0.001f) << level;
      ASSERT_NE(levels[80], levels[0]);
      for (const auto &tubes : levels) {
        for (const float level : tubes)
          ASSERT_TRUE(peak > 1.0f ? level >= 1.0f && level <= peak + 0.001f : level <= 1.0f && level >= peak - 0.001f);
      }
    }
  }
}

TEST(Ambient, AGlitchFlickersOnSomeTubesStaggered) {
  constexpr Lit LIT{false, true, true, true, true, false};
  Ambient ambient;
  std::array<uint32_t, TUBE_COUNT + 1> counts{};
  Digits firsts{};
  size_t shortest = SIZE_MAX, longest = 0;
  uint32_t overlaps = 0, separate = 0;
  for (uint32_t i = 0; i < 400; i++) {
    const auto levels = play(ambient, GLITCH, LIT, 3.0f, START + i * 3000);
    shortest = std::min(shortest, levels.size());
    longest = std::max(longest, levels.size());
    // the first and the last dark moment of each tube
    std::vector<std::pair<uint32_t, uint32_t>> dark;
    uint8_t first = 0;
    for (uint8_t tube = 0; tube < TUBE_COUNT; tube++) {
      uint32_t begin = UINT32_MAX, end = 0;
      for (uint32_t t = 0; t < levels.size(); t++) {
        ASSERT_TRUE(levels[t][tube] == 0.0f || levels[t][tube] == 1.0f);
        if (levels[t][tube] == 0.0f) {
          begin = std::min(begin, t);
          end = t;
        }
      }
      if (begin == UINT32_MAX)
        continue;
      ASSERT_TRUE(LIT[tube]);
      ASSERT_LT(end - begin, 900);
      // a tube starts with a flash of 35 ms
      if (begin == 35)
        first = tube;
      dark.emplace_back(begin, end);
    }
    counts[dark.size()]++;
    firsts[first]++;
    std::sort(dark.begin(), dark.end());
    ASSERT_EQ(dark[0].first, 35);
    for (size_t place = 1; place < dark.size(); place++) {
      ASSERT_GE(dark[place].first - dark[place - 1].first, 200);
      ASSERT_LE(dark[place].first - dark[place - 1].first, 600);
      (dark[place].first < dark[place - 1].second ? overlaps : separate)++;
    }
  }
  EXPECT_NEAR(counts[2], 200, 50);
  EXPECT_EQ(counts[2] + counts[3], 400);
  EXPECT_GE(shortest, 700);
  EXPECT_LE(shortest, 850);
  EXPECT_GE(longest, 1700);
  EXPECT_LE(longest, 2100);
  // both happens a lot
  EXPECT_GE(overlaps, 100);
  EXPECT_GE(separate, 50);
  for (uint8_t tube = 0; tube < TUBE_COUNT; tube++)
    EXPECT_NEAR(firsts[tube], LIT[tube] ? 100 : 0, 40);
}

TEST(Ambient, OneOrTwoLitTubesAreEnough) {
  for (const Lit &lit : {Lit{false, false, false, false, true, false}, Lit{true, false, false, false, true, false}}) {
    const uint32_t count = std::count(lit.begin(), lit.end(), true);
    Ambient ambient;
    for (uint32_t i = 0; i < 50; i++) {
      ASSERT_EQ(play(ambient, GLINTS, lit, 3.0f, i * 4000).size(), (count - 1) * 120 + 680);
      const auto levels = play(ambient, GLITCH, lit, 3.0f, i * 4000 + 2000);
      ASSERT_GE(levels.size(), count == 1 ? 500 : 700);
      Lit dark{};
      for (const auto &tubes : levels) {
        for (uint8_t tube = 0; tube < TUBE_COUNT; tube++)
          dark[tube] |= tubes[tube] < 1.0f;
      }
      ASSERT_EQ(dark, lit);
    }
  }
}

struct Interval {
  AmbientEffect effect;
  uint32_t shortest, longest;
};
constexpr Interval INTERVALS[] = {{WAVE, 15000, 45000}, {GLINTS, 15000, 45000}, {GLITCH, 90000, 270000}};

/// The time between two starts, over the wrap-around of the milliseconds
static std::vector<uint32_t> get_waits(Ambient &ambient, uint32_t runs, const std::function<bool(uint32_t)> &is_blocked) {
  std::vector<uint32_t> waits;
  uint32_t last = 0;
  bool was_running = true;
  for (uint32_t t = 0; waits.size() < runs; t += 50) {
    if (is_blocked(t)) {
      ambient.pause(START - MINUTE + t);
    } else {
      ambient.play(ALL_LIT, 2.0f, START - MINUTE + t);
    }
    if (ambient.is_running() && !was_running) {
      waits.push_back(t - last);
      last = t;
    }
    was_running = ambient.is_running();
    if (t > runs * 100 * MINUTE)
      break;
  }
  return waits;
}

TEST(Ambient, ComesAfterRandomTimes) {
  for (const Interval &interval : INTERVALS) {
    Ambient ambient;
    ambient.set(interval.effect, true, START - MINUTE);
    const auto waits = get_waits(ambient, 300, [](uint32_t) { return false; });
    ASSERT_EQ(waits.size(), 300);
    const uint32_t range = interval.longest - interval.shortest;
    EXPECT_GE(*std::min_element(waits.begin(), waits.end()), interval.shortest);
    EXPECT_LE(*std::max_element(waits.begin(), waits.end()), interval.longest + 50);
    // anywhere in the range
    EXPECT_LE(*std::min_element(waits.begin(), waits.end()), interval.shortest + range / 20);
    EXPECT_GE(*std::max_element(waits.begin(), waits.end()), interval.longest - range / 20);
  }
}

TEST(Ambient, WhatIsDueDuringAPauseIsLeftOut) {
  for (const AmbientEffect effect : ALL_AMBIENT) {
    Ambient ambient;
    ambient.set(effect, true, START - MINUTE);
    // eight hours, e.g. at night
    for (uint32_t t = 0; t < 8 * 60 * MINUTE; t += 1000)
      ambient.pause(START - MINUTE + t);
    uint32_t t = 8 * 60 * MINUTE;
    uint32_t soon = 0;
    // how often it comes right after the rest that follows a pause: only by chance
    for (int i = 0; i < 100; i++) {
      bool played = false;
      for (const uint32_t end = t + 6000; t < end; t += 50) {
        ambient.play(ALL_LIT, 2.0f, START - MINUTE + t);
        played |= ambient.is_running();
      }
      soon += played;
      for (const uint32_t end = t + 10 * MINUTE; t < end; t += 1000)
        ambient.pause(START - MINUTE + t);
    }
    EXPECT_LE(soon, 55) << int(effect);
  }
}

TEST(Ambient, ShortPausesDontStopItForGood) {
  // the nixie effect every 30 seconds
  for (const Interval &interval : INTERVALS) {
    Ambient ambient;
    ambient.set(interval.effect, true, START - MINUTE);
    const auto waits = get_waits(ambient, 200, [](uint32_t t) { return t % 30000 < 1200; });
    uint64_t total = 0;
    for (const uint32_t wait : waits)
      total += wait;
    EXPECT_LT(total / waits.size(), (interval.shortest + interval.longest) / 2 * 1.2) << int(interval.effect);
  }
}

TEST(Ambient, OneWaitsForTheEndOfTheOther) {
  Ambient ambient;
  for (const AmbientEffect effect : ALL_AMBIENT)
    ambient.set(effect, true, START);
  // The first is the wave, a second long. Then the glint, and then the glitch.
  uint32_t runs = 0;
  uint32_t end = 0;
  for (uint32_t t = 0; t < 4400; t++) {
    ambient.play(ALL_LIT, 2.0f, START + t);
    if (t < 1000) {
      ASSERT_FLOAT_EQ(ambient.get_level(0, START + 100), 0.4f);
    }
    if (t == 1000 || t == 2160) {
      ASSERT_TRUE(ambient.is_running());
      runs++;
    }
    if (ambient.is_running())
      end = t;
  }
  EXPECT_EQ(runs, 2);
  EXPECT_GE(end, 1000 + 920 + 700 - 1);
  EXPECT_LE(end, 1000 + 1160 + 2100);
}

struct AmbientProbe : Ambient {
  using Ambient::effect_;
};

TEST(Ambient, ThereIsARestBetweenTwoAndNoneWaitsForever) {
  // the defaults, and much more than there is time for
  for (const uint32_t seconds : {0, 20}) {
    AmbientProbe ambient;
    for (const AmbientEffect effect : ALL_AMBIENT) {
      ambient.set(effect, true, START - MINUTE);
      ambient.set_speed(effect, 25, START - MINUTE);
      if (seconds > 0)
        ambient.set_interval(effect, seconds, START - MINUTE);
    }
    // the switches showed them all
    ambient.pause(START - MINUTE);
    std::array<uint32_t, 3> last{}, longest{}, counts{};
    uint32_t end = 0, shortest_rest = UINT32_MAX;
    bool was_running = false;
    for (uint32_t t = 0; t < 10 * 60 * MINUTE; t += 50) {
      ambient.play(ALL_LIT, 2.0f, START - MINUTE + t);
      if (ambient.is_running() && !was_running) {
        shortest_rest = std::min(shortest_rest, t - end);
        const auto index = static_cast<size_t>(ambient.effect_);
        longest[index] = std::max(longest[index], t - last[index]);
        last[index] = t;
        counts[index]++;
      }
      if (!ambient.is_running() && was_running)
        end = t;
      was_running = ambient.is_running();
    }
    EXPECT_EQ(shortest_rest, 5000);
    for (size_t index = 0; index < 3; index++) {
      SCOPED_TRACE(index);
      // at most the two others come before it, each with its rest
      EXPECT_LE(longest[index], (seconds > 0 ? 30000 : INTERVALS[index].longest) + 3 * (5000 + 9000));
      EXPECT_GE(counts[index], 100);
    }
    if (seconds > 0) {
      EXPECT_NEAR(counts[0], counts[2], counts[0] / 5);
    }
  }
}

TEST(Ambient, RestsAfterAPauseButNotForSomebodyWhoWantsToSeeIt) {
  for (const AmbientEffect effect : ALL_AMBIENT) {
    for (const bool speed : {true, false}) {
      Ambient ambient;
      ambient.set(WAVE, true, START - MINUTE);
      ambient.set_interval(WAVE, 20, START - MINUTE);
      // the wave is often due in one of the rests
      uint32_t now = START - MINUTE;
      for (int i = 0; i < 100; i++) {
        ambient.pause(now);
        for (const uint32_t end = now + 5000; now != end; now += 50) {
          ambient.play(ALL_LIT, 2.0f, now);
          ASSERT_FALSE(ambient.is_running());
        }
      }
      now -= 50;
      if (speed) {
        ambient.set_speed(effect, 50, now);
      } else {
        ambient.set(effect, false, now);
        ambient.set(effect, true, now);
      }
      ambient.play(ALL_LIT, 2.0f, now);
      ASSERT_TRUE(ambient.is_running());
    }
  }
}

TEST(Ambient, WhatSomebodyWantsToSeeComesBeforeTheOthers) {
  for (const AmbientEffect effect : ALL_AMBIENT) {
    AmbientProbe ambient;
    for (const AmbientEffect other : ALL_AMBIENT) {
      ambient.set(other, true, START);
      ambient.pause(START);
    }
    // all of them are due
    ambient.set_speed(effect, 50, START + 10 * MINUTE);
    ambient.play(ALL_LIT, 2.0f, START + 10 * MINUTE);
    ASSERT_TRUE(ambient.is_running());
    EXPECT_EQ(ambient.effect_, effect);
  }
}

TEST(Ambient, TheIntervalSetsHowOftenItComes) {
  for (const AmbientEffect effect : ALL_AMBIENT) {
    for (const uint32_t seconds : {20, 100, 3600}) {
      SCOPED_TRACE(::testing::Message() << int(effect) << " " << seconds);
      Ambient ambient;
      ambient.set(effect, true, START - MINUTE);
      ambient.pause(START - MINUTE);
      ambient.set_interval(effect, seconds, START - MINUTE);
      const auto waits = get_waits(ambient, 60, [](uint32_t) { return false; });
      ASSERT_EQ(waits.size(), 60);
      uint64_t total = 0;
      for (const uint32_t wait : waits) {
        ASSERT_GE(wait, seconds * 500);
        ASSERT_LE(wait, seconds * 1500 + 50);
        total += wait;
      }
      EXPECT_NEAR(total / waits.size(), seconds * 1000, seconds * 150);
    }
  }
}

TEST(Ambient, ANewIntervalDoesNotPlayIt) {
  Ambient ambient;
  // switched off it stays off
  ambient.set_interval(WAVE, 20, START);
  EXPECT_FALSE(ambient.is_active());
  // something to show stays
  ambient.set(WAVE, true, START);
  ambient.set_interval(WAVE, 30, START);
  ambient.play(ALL_LIT, 2.0f, START);
  EXPECT_TRUE(ambient.is_running());
  // the time starts anew, but not with the same interval
  ambient.set_interval(WAVE, 600, START + 1000);
  for (uint32_t t = 1000; t < 300000; t += 50) {
    ambient.play(ALL_LIT, 2.0f, START + t);
    ambient.set_interval(WAVE, 600, START + t);
    ASSERT_FALSE(ambient.is_running());
  }
  uint32_t t = 300000;
  for (; t < 902000 && !ambient.is_running(); t += 50) {
    ambient.play(ALL_LIT, 2.0f, START + t);
    ambient.set_interval(WAVE, 600, START + t);
  }
  EXPECT_TRUE(ambient.is_running());
}

TEST(Ambient, ASwitchStartsAndEndsItAtOnce) {
  for (const AmbientEffect effect : ALL_AMBIENT) {
    Ambient ambient;
    ambient.play(ALL_LIT, 2.0f, START);
    ambient.set(effect, true, START + 10);
    ambient.play(ALL_LIT, 2.0f, START + 20);
    EXPECT_TRUE(ambient.is_running());
    // the same again changes nothing
    ambient.set(effect, true, START + 30);
    // another one goes off
    for (const AmbientEffect other : ALL_AMBIENT) {
      if (other != effect) {
        ambient.set(other, true, START + 30);
        ambient.set(other, false, START + 40);
      }
    }
    EXPECT_TRUE(ambient.is_running());
    ambient.set(effect, false, START + 50);
    EXPECT_FALSE(ambient.is_running());
    EXPECT_EQ(ambient.get_level(0, START + 50), 1.0f);
    ambient.play(ALL_LIT, 2.0f, START + 10 * MINUTE);
    EXPECT_FALSE(ambient.is_running());
  }
}

TEST(Ambient, TheSpeedChangesTheLength) {
  for (const AmbientEffect effect : ALL_AMBIENT) {
    for (const uint32_t percent : {25, 50, 200}) {
      Ambient normal, other;
      other.set_speed(effect, percent, START);
      const auto levels = play(other, effect, ALL_LIT, 2.0f, START), normal_levels = play(normal, effect, ALL_LIT, 2.0f, START);
      ASSERT_NEAR(levels.size(), normal_levels.size() * 100 / percent, 1);
      for (size_t t = 0; t < levels.size(); t++)
        ASSERT_EQ(levels[t], normal_levels[t * percent / 100]);
    }
  }
}

TEST(Ambient, ANewSpeedPlaysItOnce) {
  for (const AmbientEffect effect : ALL_AMBIENT) {
    for (const bool on : {true, false}) {
      Ambient ambient;
      ambient.set(effect, on, START);
      // the same speed as before
      ambient.set_speed(effect, 100, START);
      ambient.play(ALL_LIT, 2.0f, START);
      ASSERT_EQ(ambient.is_running(), on);
      ASSERT_EQ(ambient.is_active(), on);
      for (const uint32_t percent : {50, 200}) {
        // the second one while the first still plays
        const uint32_t now = START + 1000 - percent;
        ambient.set_speed(effect, percent, now);
        ASSERT_FALSE(ambient.is_running());
        ASSERT_TRUE(ambient.is_active());
        ambient.play(ALL_LIT, 2.0f, now);
        ASSERT_TRUE(ambient.is_running());
      }
      // another one that is off doesn't end it
      const AmbientEffect other = effect == WAVE ? GLITCH : WAVE;
      ambient.set_speed(other, 150, START + 900);
      ASSERT_TRUE(ambient.is_running());
      uint32_t starts = 0;
      bool was_running = true;
      for (uint32_t t = 900; t < 10 * MINUTE; t += 10) {
        ambient.play(ALL_LIT, 2.0f, START + t);
        starts += ambient.is_running() && !was_running;
        was_running = ambient.is_running();
      }
      if (!on) {
        // at most the other one, if it didn't follow at once
        ASSERT_LE(starts, 1);
        ASSERT_FALSE(ambient.is_active());
      } else {
        ASSERT_GE(starts, 1);
      }
    }
  }
}

TEST(Ambient, ANewSpeedDuringAPauseDoesNotPlayItLater) {
  Ambient ambient;
  ambient.set_speed(WAVE, 50, START);
  ambient.pause(START + 10);
  EXPECT_FALSE(ambient.is_active());
  ambient.play(ALL_LIT, 2.0f, START + 20);
  EXPECT_FALSE(ambient.is_running());
}

// From here on in the display

/// All tubes have the normal light
static bool is_steady(const LoopClock &clock) {
  return std::all_of(clock.picture.lit_us.begin(), clock.picture.lit_us.end(), [&](uint16_t lit_us) { return lit_us == clock.picture.lit_us[0]; });
}

TEST(AmbientDisplay, OnlyChangesTheLight) {
  for (const AmbientEffect effect : ALL_AMBIENT) {
    LoopClock clock(12 * 3600, 500);
    clock.display.set_brightness(0.25f);  // 325 us
    clock.run(100);
    EXPECT_FALSE(clock.display.is_animating());
    clock.display.set_ambient(effect, true, clock.now);
    uint32_t changed = 0;
    clock.run(2100, [&] {
      EXPECT_EQ(clock.picture.digits, clock.get_time());
      EXPECT_EQ(clock.dots[0], clock.get_time()[5] % 2 == 0 ? 0.325f : 0.0f);
      EXPECT_FALSE(clock.display.is_busy());
      changed += !is_steady(clock);
      if (!clock.display.is_animating()) {
        EXPECT_TRUE(is_steady(clock));
      }
    });
    EXPECT_GE(changed, 10);
    EXPECT_FALSE(clock.display.is_animating());
  }
}

TEST(AmbientDisplay, ANewSpeedShowsItWhileItIsOff) {
  for (const AmbientEffect effect : ALL_AMBIENT) {
    LoopClock clock(12 * 3600, 500);
    clock.display.set_brightness(0.25f);
    clock.run(100);
    clock.display.set_ambient_speed(effect, 200, clock.now);
    uint32_t changed = 0;
    clock.run(1200, [&] { changed += !is_steady(clock); });
    EXPECT_GE(changed, 5);
    clock.run(10 * MINUTE, [&] {
      ASSERT_TRUE(is_steady(clock));
      ASSERT_FALSE(clock.display.is_animating());
    });
  }
}

TEST(AmbientDisplay, TheLightOfTheWave) {
  LoopClock clock(12 * 3600, 500);
  clock.display.set_brightness(0.25f);
  clock.display.set_tube_scale(1, 0.5f);
  clock.display.set_ambient(WAVE, true, clock.now + 10);
  clock.run(110);
  EXPECT_EQ(clock.picture.lit_us, (LitTimes{130, 163, 325, 325, 325, 325}));
  clock.run(200);
  EXPECT_EQ(clock.picture.lit_us[0], 650);
  // 180 ms of the second tube
  EXPECT_LT(clock.picture.lit_us[1], 163);
  EXPECT_EQ(clock.picture.lit_us[5], 325);
  // the tube with half of the light gets twice of it, too
  clock.run(120);
  EXPECT_EQ(clock.picture.lit_us[1], 325);
}

struct Blocker {
  const char *name;
  std::function<void(LoopClock &)> start;
};
static const Blocker BLOCKERS[] = {
    {"digit cleaning", [](LoopClock &c) { c.display.start_protection(TUBE_COUNT, BLANK, 60000, c.now); }},
    {"calibration", [](LoopClock &c) { c.display.set_calibrating(true); }},
    {"state", [](LoopClock &c) { c.display.set_status_display(true); }},
    {"sleep animation", [](LoopClock &c) { c.display.set_awake(false, c.now); }},
    {"tubes off",
     [](LoopClock &c) {
       c.display.set_sleep_animation(SwitchAnimation::NONE);
       c.display.set_sleep_fade(false);
       c.display.set_awake(false, c.now);
     }},
    {"wake animation",
     [](LoopClock &c) {
       c.display.set_awake(false, c.now - 10000);
       c.display.set_awake(true, c.now);
     }},
    {"no brightness", [](LoopClock &c) { c.display.set_brightness(0.0f); }},
    {"fade of the light", [](LoopClock &c) { c.display.set_brightness(0.25f, 0.5f); }},
    {"effect of the whole display",
     [](LoopClock &c) {
       c.display.set_display_effect(Effect::SHIFT_LEFT);
       c.display.set_effect_speed(50);
       c.display.show_text("424242", 0, c.now);
     }},
    {"effect over the time",
     [](LoopClock &c) {
       c.display.set_display_effect(Effect::DECODE);
       c.display.set_effect_speed(50);
       c.display.set_time(12, 0, 30, c.now);
     }},
    {"no time", [](LoopClock &c) { c.display.clear(c.now); }},
    {"dark text", [](LoopClock &c) { c.display.show_text("      ", 0, c.now); }},
};

/// Right after the start of `blocker`, before the next interval
static void expect_no_ambient(LoopClock &clock) {
  clock.picture = clock.display.get_picture(clock.now);
  if (!clock.picture.cleaning && clock.display.is_lit(clock.now)) {
    // the other effects have no levels here, but the animations hide tubes
    for (const uint16_t lit_us : clock.picture.lit_us)
      EXPECT_TRUE(lit_us == 0 || lit_us == *std::max_element(clock.picture.lit_us.begin(), clock.picture.lit_us.end()));
  }
}

TEST(AmbientDisplay, OtherPicturesEndItAndLeaveItOut) {
  for (const Blocker &blocker : BLOCKERS) {
    for (const AmbientEffect effect : ALL_AMBIENT) {
      SCOPED_TRACE(::testing::Message() << blocker.name << " " << int(effect));
      const bool is_state = std::string_view(blocker.name) == "state";
      for (const bool runs_before : {true, false}) {
        LoopClock clock(12 * 3600, 100);
        clock.display.set_brightness(0.25f);
        clock.display.set_wake_animation(SwitchAnimation::ONE_BY_ONE);
        // without a fade of the other effects
        clock.display.set_wake_fade(false);
        clock.display.set_sleep_fade(false);
        if (runs_before) {
          clock.display.set_ambient(effect, true, clock.now);
          clock.run(60);
          ASSERT_TRUE(clock.display.is_animating());
          ASSERT_FALSE(is_steady(clock));
        }
        blocker.start(clock);
        if (is_state)
          clock.display.update_status({.power_on = true}, clock.now);
        if (!runs_before)
          clock.display.set_ambient(effect, true, clock.now);
        if (is_state) {
          // the address of a clock without a time
          clock.display.clear(clock.now);
          for (uint32_t t = 0; t < 2000; t += 10)
            clock.display.update_status({.wifi = true, .address = 42}, clock.now + t);
          ASSERT_EQ(clock.display.get_shown_state(), State::PENDING);
        }
        expect_no_ambient(clock);
        // only the main loop, so that no interval changes the picture
        for (uint32_t t = 0; t < 1500; t += 10) {
          clock.now += 10;
          expect_no_ambient(clock);
        }
        if (HasFailure())
          return;
      }
    }
  }
}

TEST(AmbientDisplay, WhatIsDueDuringACleaningIsLeftOut) {
  LoopClock clock(12 * 3600, 100);
  clock.display.set_brightness(0.25f);
  clock.display.set_ambient(WAVE, true, clock.now);
  uint32_t soon = 0;
  for (int i = 0; i < 30; i++) {
    clock.display.start_protection(TUBE_COUNT, BLANK, 5 * MINUTE, clock.now);
    for (uint32_t t = 0; t < 5 * MINUTE; t += 1000, clock.now += 1000)
      ASSERT_TRUE(clock.display.get_picture(clock.now).cleaning);
    bool played = false;
    // with the rest after it
    clock.run(6000, [&] {
      ASSERT_FALSE(clock.picture.cleaning);
      played |= clock.display.is_animating();
    });
    soon += played;
  }
  // only by chance: it comes every 15 to 45 s
  EXPECT_LE(soon, 20);
}

TEST(AmbientDisplay, TheLargerOneOfGlowAndTheEffectCounts) {
  LoopClock both(12 * 3600, 300), glow(12 * 3600, 300), wave(12 * 3600, 300);
  for (LoopClock *each : {&both, &glow, &wave}) {
    each->display.set_brightness(0.25f);
    if (each != &wave)
      each->display.set_digit_effect(Effect::GLOW);
    if (each != &glow)
      each->display.set_ambient(WAVE, true, each->now);
  }
  // the last tube is bright from 100 to 300 ms after the next change of the second
  uint32_t overlaps = 0;
  for (int i = 0; i < 110; i++) {
    for (LoopClock *each : {&both, &glow, &wave})
      each->run(10);
    const uint16_t glow_us = glow.picture.lit_us[5], wave_us = wave.picture.lit_us[5];
    if (wave_us < 325)
      continue;
    EXPECT_EQ(both.picture.lit_us[5], std::max(glow_us, wave_us));
    overlaps += glow_us > 325 && wave_us > 325;
  }
  EXPECT_GE(overlaps, 5);
}

/// The blinking zeros of the timer and the countdown
TEST(AmbientDisplay, BlinkingZerosStayAsTheyAre) {
  for (const bool timer : {true, false}) {
    LoopClock clock(12 * 3600);
    clock.display.set_brightness(0.25f);
    clock.display.set_timer_end(20000);
    if (timer) {
      clock.display.start_timer(1, clock.now);
    } else {
      clock.display.set_countdown_target(1798000000 + 12 * 3600 + 1);
      clock.display.set_face(Face::COUNTDOWN, clock.now);
    }
    // before the end it plays
    clock.display.set_ambient(WAVE, true, clock.now);
    clock.run(500);
    EXPECT_FALSE(is_steady(clock));
    clock.run(600);
    for (int i = 0; i < 100; i++) {
      for (const AmbientEffect effect : ALL_AMBIENT) {
        clock.display.set_ambient(effect, false, clock.now);
        clock.display.set_ambient(effect, true, clock.now);
      }
      clock.run(100, [&] {
        EXPECT_TRUE(is_steady(clock)) << timer;
        EXPECT_FALSE(clock.display.is_animating());
      });
    }
    if (timer) {
      // without the blinking it is a steady picture
      clock.display.set_timer_blink(false);
      clock.display.set_ambient(WAVE, false, clock.now);
      clock.display.set_ambient(WAVE, true, clock.now);
      clock.run(100);
      EXPECT_FALSE(is_steady(clock));
    }
  }
}

TEST(AmbientDisplay, PlaysOverEverythingElse) {
  const std::pair<const char *, std::function<void(LoopClock &)>> pictures[] = {
      {"face", [](LoopClock &c) { c.display.set_face(Face::PERCENT, c.now); }},
      {"timer", [](LoopClock &c) { c.display.start_timer(600, c.now); }},
      {"text", [](LoopClock &c) { c.display.show_text("424242", 0, c.now); }},
      {"value", [](LoopClock &c) { c.display.show_values("unix_time", 60000, c.now); }},
      {"hh:mm", [](LoopClock &c) { c.display.set_show_seconds(false); }},
  };
  for (const auto &[name, start] : pictures) {
    for (const AmbientEffect effect : ALL_AMBIENT) {
      SCOPED_TRACE(::testing::Message() << name << " " << int(effect));
      LoopClock clock(12 * 3600), plain(12 * 3600);
      for (LoopClock *each : {&clock, &plain}) {
        start(*each);
        each->run(100);
      }
      clock.display.set_ambient(effect, true, clock.now);
      uint32_t changed = 0;
      for (int i = 0; i < 110; i++) {
        clock.run(10);
        plain.run(10);
        EXPECT_EQ(clock.picture.digits, plain.picture.digits);
        EXPECT_EQ(clock.dots, plain.dots);
        for (uint8_t tube = 0; tube < TUBE_COUNT; tube++)
          changed += clock.picture.digits[tube] <= 9 && clock.picture.lit_us[tube] != plain.picture.lit_us[tube];
      }
      EXPECT_GE(changed, 5);
    }
  }
}

TEST(AmbientDisplay, DoesNotPlayAtTheStart) {
  for (const SwitchAnimation animation : {SwitchAnimation::NONE, SwitchAnimation::ONE_BY_ONE_FLIP}) {
    for (const uint32_t start : {0U, START, 123456U}) {
      // the restored switches come before the first picture
      ClockDisplay display;
      display.set_wake_animation(animation);
      display.set_wake_fade(false);
      for (const AmbientEffect effect : ALL_AMBIENT) {
        display.set_ambient(effect, true, start);
        display.set_ambient_speed(effect, 50, start);
      }
      display.set_wave_direction(WaveDirection::TO_CENTER, start);
      display.get_picture(start + 5);
      display.set_awake(true, start + 10);
      display.set_brightness(0.25f);
      for (uint32_t t = 10; t < 5000; t += 10) {
        display.set_time(12, 0, t / 1000, start + t);
        const LitTimes lit_us = display.get_picture(start + t).lit_us;
        for (const uint16_t tube_us : lit_us)
          ASSERT_TRUE(tube_us == 325 || (tube_us == 0 && t < 900)) << t;
      }
    }
  }
}

/// Everything together with Glow, Fade and Crossfade. The parameters: the switches as bits, and the digit effect.
class AmbientCombination : public ::testing::TestWithParam<std::tuple<int, Effect>> {};
INSTANTIATE_TEST_SUITE_P(All, AmbientCombination,
                         ::testing::Combine(::testing::Range(1, 8), ::testing::Values(Effect::GLOW, Effect::FADE, Effect::CROSSFADE)),
                         [](const auto &info) {
                           return std::to_string(std::get<0>(info.param)) + "_" + std::to_string(static_cast<int>(std::get<1>(info.param)));
                         });

TEST_P(AmbientCombination, DisturbsNoDigitEffectAtAnyBrightness) {
  const auto &[switches, digit_effect] = GetParam();
  for (const int percent : {1, 10, 25, 50, 65, 75, 85, 99, 100}) {
    for (const uint16_t fade_min : {20, 30, 100}) {
      SCOPED_TRACE(::testing::Message() << percent << " % " << fade_min);
      LoopClock clock(12 * 3600 + 59 * 60 + 56, 0), plain(12 * 3600 + 59 * 60 + 56, 0);
      for (LoopClock *each : {&clock, &plain}) {
        each->display.set_digit_effect(digit_effect);
        // the gamma of the light
        each->display.set_brightness(std::pow(percent / 100.0f, 2.2f));
        each->display.set_fade_minimum(fade_min);
        each->display.set_tube_scale(5, 0.7f);
      }
      for (int i = 0; i < 700; i++) {
        // each one that is on plays all the time
        if (i % 130 == 0) {
          for (const AmbientEffect effect : ALL_AMBIENT) {
            clock.display.set_ambient(effect, false, clock.now);
            clock.display.set_ambient(effect, switches & 1 << static_cast<int>(effect), clock.now);
          }
        }
        clock.run(10);
        plain.run(10);
        ASSERT_EQ(clock.picture.digits, plain.picture.digits);
        ASSERT_EQ(clock.picture.old_digits, plain.picture.old_digits);
        for (uint8_t tube = 0; tube < TUBE_COUNT; tube++) {
          const uint32_t light = clock.picture.lit_us[tube] + clock.picture.old_lit_us[tube];
          const uint32_t normal = plain.picture.lit_us[tube] + plain.picture.old_lit_us[tube];
          // a tube that fades to the dark stays dark
          ASSERT_TRUE(normal > 0 || light == 0);
          ASSERT_LE(light, 2 * normal + 1);
          // only the glitch goes below the shortest pulse of a fade
          ASSERT_TRUE(light >= std::min<uint32_t>(normal, fade_min) || (light == 0 && switches & 4));
        }
      }
    }
  }
}

TEST(AmbientDisplay, TheWearFollowsTheLight) {
  // a lot of glitches, and a lot of waves with room for more light
  for (const AmbientEffect effect : {GLITCH, WAVE}) {
    LoopClock clock(12 * 3600), plain(12 * 3600);
    double light = 0;
    for (LoopClock *each : {&clock, &plain}) {
      each->wear = {};
      // counts from now on
      each->wear.update({all_tubes(BLANK), {}, TUBE_COUNT}, each->now);
      each->display.set_brightness(0.25f);
    }
    for (int i = 0; i < 13000; i++) {
      if (i % 100 == 0) {
        clock.display.set_ambient(effect, false, clock.now);
        clock.display.set_ambient(effect, true, clock.now);
      }
      clock.run(10);
      plain.run(10);
      if (i < 12000) {
        for (const uint16_t lit_us : clock.picture.lit_us)
          light += lit_us * 10;
      }
    }
    double wear = 0, plain_wear = 0;
    for (uint8_t tube = 0; tube < TUBE_COUNT; tube++) {
      wear += clock.wear.get_lit_hours(tube);
      plain_wear += plain.wear.get_lit_hours(tube);
    }
    EXPECT_NEAR(wear, light / 3600000 / SLOT_US, wear * 0.001);
    EXPECT_EQ(wear < plain_wear, effect == GLITCH);
  }
}

TEST(AmbientDisplay, AllOfThemComeWithEverythingElseOn) {
  // an hour with the nixie effect and a value every 30 s, over the wrap-around of the milliseconds
  ClockDisplay display;
  uint32_t now = START - 30 * MINUTE;
  display.set_awake(true, now - 5000);
  display.set_brightness(0.25f);
  display.set_digit_effect(Effect::FLIP_SEQUENCE);
  display.set_display_effect(Effect::RUBBER_BAND);
  display.set_extra_face(Face::HUMIDITY, true);
  display.set_humidity(34);
  for (const AmbientEffect effect : ALL_AMBIENT)
    display.set_ambient(effect, true, now);
  uint32_t dark = 0, bright = 0, animated = 0;
  for (uint32_t t = 0; t < 60 * MINUTE; t += 25, now += 25) {
    const uint32_t s = t / 1000;
    display.set_time(12 + s / 3600, s / 60 % 60, s % 60, now);
    const Picture picture = display.get_picture(now);
    for (uint8_t tube = 0; tube < TUBE_COUNT; tube++) {
      if (picture.digits[tube] > 9)
        continue;
      dark += picture.lit_us[tube] == 0;
      bright += picture.lit_us[tube] > 325;
    }
    animated += display.is_animating();
  }
  // 12 to 60 glitches, and about 100 waves
  EXPECT_GT(dark, 12 * 5);
  EXPECT_GT(bright, 500);
  // most of the time nothing moves, so the main loop can rest
  EXPECT_LT(animated, 60 * MINUTE / 25 * 0.4);
}
