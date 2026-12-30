#include <gtest/gtest.h>

#include <map>
#include <set>
#include <tuple>
#include <vector>

#include "loop_clock.h"

using namespace esphome::nixie_tubes;

using Lit = std::array<bool, TUBE_COUNT>;
using Levels = std::array<float, TUBE_COUNT>;
using RowLevels = std::array<float, ROW_LENGTH>;
constexpr Lit ALL_LIT{true, true, true, true, true, true};
// the milliseconds wrap around soon
constexpr uint32_t START = 0U - 5000;
constexpr uint32_t MINUTE = 60000;

TEST(StepClock, CountsStepsHoweverOftenItIsAsked) {
  StepClock clock;
  clock.take(START);
  uint32_t steps = 0;
  for (uint32_t t = 0; t <= 10000; t += 16)
    steps += clock.take(START + t);
  EXPECT_EQ(steps, 1000);
  // nobody has seen what was in a long gap
  EXPECT_EQ(clock.take(START + 20000), 0);
  EXPECT_EQ(clock.take(START + 20020), 2);
}

/// The levels of all candles every 10 ms, after they have come
static std::vector<RowLevels> burn(uint16_t draft, uint32_t duration, uint16_t intensity = 80) {
  RandomNumbers random;
  Candles candles;
  candles.set_draft(draft);
  candles.set_intensity(intensity);
  candles.set_on(true);
  std::vector<RowLevels> out;
  for (uint32_t t = 0; t < duration + 2000; t += 10) {
    candles.update(START + t, random);
    if (t < 2000)
      continue;
    out.emplace_back();
    for (uint8_t light = 0; light < ROW_LENGTH; light++)
      out.back()[light] = candles.get_level(light, SLOT_US, MIN_FADE_US);
  }
  return out;
}
/// The part of the seconds in which a flame moves clearly
static float get_unrest(const std::vector<RowLevels> &levels, uint8_t light) {
  uint32_t restless = 0;
  for (size_t start = 0; start + 100 <= levels.size(); start += 100) {
    float low = 1.0f, high = 0.0f;
    for (size_t i = start; i < start + 100; i++) {
      low = std::min(low, levels[i][light]);
      high = std::max(high, levels[i][light]);
    }
    restless += high - low > 0.25f;
  }
  return restless * 100.0f / levels.size();
}

TEST(Candles, AreSteadyInStillAirAndRestlessInADraft) {
  const auto still = burn(0, 10 * MINUTE, 50), normal = burn(25, 10 * MINUTE, 50), windy = burn(100, 10 * MINUTE, 50);
  for (uint8_t light = 0; light < ROW_LENGTH; light++) {
    EXPECT_LT(get_unrest(still, light), 0.08f);
    EXPECT_NEAR(get_unrest(normal, light), 0.12f, 0.05f);
    EXPECT_NEAR(get_unrest(windy, light), 0.28f, 0.08f);
  }
  // more than 100 % is the same
  EXPECT_EQ(burn(100, 1000), burn(500, 1000));
}

TEST(Candles, StayInTheirRangeWithoutJumps) {
  for (const auto &[draft, mean] : {std::pair<uint16_t, double>{0, 0.65}, {25, 0.595}, {100, 0.51}}) {
    double sum = 0;
    const auto levels = burn(draft, 10 * MINUTE);
    for (size_t i = 0; i < levels.size(); i++) {
      for (uint8_t light = 0; light < ROW_LENGTH; light++) {
        ASSERT_GE(levels[i][light], 0.079f);
        ASSERT_LE(levels[i][light], 1.0f);
        if (i > 0) {
          ASSERT_NEAR(levels[i][light], levels[i - 1][light], 0.04f);
        }
        sum += levels[i][light];
      }
    }
    EXPECT_NEAR(sum / levels.size() / ROW_LENGTH, mean, 0.02);
  }
}

TEST(Candles, NeverFlicker) {
  // The eye sees a flicker best at about 10 Hz. What is left of the light after taking away its average over 0.1 s is faster than that.
  for (const uint16_t draft : {0, 25, 100}) {
    const auto levels = burn(draft, 10 * MINUTE);
    double sum = 0;
    for (size_t i = 5; i + 5 < levels.size(); i++) {
      double average = 0;
      for (size_t j = i - 5; j <= i + 5; j++)
        average += levels[j][2] / 11;
      sum += (levels[i][2] - average) * (levels[i][2] - average);
    }
    EXPECT_LT(std::sqrt(sum / levels.size()), 0.004) << draft;
  }
}

TEST(Candles, MoveFurtherWithMoreIntensity) {
  auto get_range = [](uint16_t draft, uint16_t intensity) {
    std::vector<float> levels;
    for (const RowLevels &all : burn(draft, 10 * MINUTE, intensity))
      levels.push_back(all[0]);
    std::sort(levels.begin(), levels.end());
    return levels[levels.size() * 98 / 100] - levels[levels.size() * 2 / 100];
  };
  for (const uint16_t draft : {25, 100}) {
    EXPECT_EQ(get_range(draft, 0), 0.0f);
    EXPECT_LT(get_range(draft, 20), 0.45f);
    EXPECT_GT(get_range(draft, 50), 0.45f);
    EXPECT_GT(get_range(draft, 100), get_range(draft, 50) + 0.05f);
  }
  // more than 100 % is the same
  EXPECT_EQ(burn(25, 1000, 100), burn(25, 1000, 500));
}

TEST(Candles, NeverGetBelowTheShortestPulse) {
  RandomNumbers random;
  Candles candles;
  candles.set_draft(100);
  candles.set_intensity(100);
  candles.set_on(true);
  float darkest = 1.0f;
  for (uint32_t t = 0; t < MINUTE; t += 10) {
    candles.update(START + t, random);
    for (const uint16_t min_us : {30, 100}) {
      for (const float lit_us : {101.0f, 150.0f, 300.0f, 1000.0f})
        ASSERT_GE(candles.get_level(0, lit_us, min_us) * lit_us, min_us - 0.1f);
      for (const float lit_us : {0.0f, 20.0f, 30.0f})
        ASSERT_EQ(candles.get_level(0, lit_us, min_us), 1.0f);
    }
    darkest = std::min(darkest, candles.get_level(0, MIN_LIT_US, MIN_FADE_US));
  }
  // they still move at the lowest brightness
  EXPECT_LT(darkest, 0.5f);
}

/// How much two flames do the same, from -1 to 1. The second one `delay` steps later.
static double correlate(const std::vector<RowLevels> &levels, uint8_t a, uint8_t b, int delay) {
  double sum_a = 0, sum_b = 0, aa = 0, bb = 0, ab = 0;
  const int count = static_cast<int>(levels.size()) - 200;
  for (int i = 100; i < count + 100; i++) {
    const double x = levels[i][a], y = levels[i + delay][b];
    sum_a += x, sum_b += y, aa += x * x, bb += y * y, ab += x * y;
  }
  return (ab - sum_a * sum_b / count) / std::sqrt((aa - sum_a * sum_a / count) * (bb - sum_b * sum_b / count));
}

TEST(Candles, ShareTheDraftButNotTheirFlicker) {
  const uint8_t first = 0, last = TUBE_COUNT - 1;
  // in still air each one is alone
  EXPECT_NEAR(correlate(burn(0, 10 * MINUTE), first, last, 0), 0.0, 0.2);
  const auto windy = burn(100, 10 * MINUTE);
  const double together = correlate(windy, first, last, 0);
  EXPECT_GT(together, 0.1);
  EXPECT_LT(together, 0.8);
  // it runs over them in both directions, so the last one can be later or earlier
  EXPECT_GT(correlate(windy, first, last, 80), 0.1);
  EXPECT_GT(correlate(windy, first, last, -80), 0.1);
  // neighbors have more in common, also a tube and the dot next to it
  EXPECT_GT(correlate(windy, 0, 1, 0), together + 0.1);
  EXPECT_GT(correlate(windy, 1, TUBE_COUNT, 0), together + 0.1);
}

TEST(Gust, RunsOverTheTubesAndDotsAsOneRow) {
  std::array<uint32_t, ROW_LENGTH> places;
  for (uint32_t light = 0; light < ROW_LENGTH; light++)
    places[light] = row_place(light);
  EXPECT_EQ(places, (std::array<uint32_t, ROW_LENGTH>{0, 1, 3, 4, 6, 7, 2, 5}));

  using From = Gust::From;
  using Starts = std::array<uint32_t, ROW_LENGTH>;
  for (const auto &[from, place, starts] : {std::tuple{From::LEFT, 3, Starts{0, 10, 20, 30, 40, 50, 60, 70}},
                                            std::tuple{From::RIGHT, 3, Starts{70, 60, 50, 40, 30, 20, 10, 0}},
                                            std::tuple{From::FRONT, 3, Starts{}},
                                            std::tuple{From::ONE_PLACE, 3, Starts{30, 20, 10, 0, 10, 20, 30, 40}},
                                            std::tuple{From::ONE_PLACE, 7, Starts{70, 60, 50, 40, 30, 20, 10, 0}}}) {
    const Gust gust{from, static_cast<uint8_t>(place), 10, 40, 0.5f};
    for (uint32_t to = 0; to < ROW_LENGTH; to++) {
      EXPECT_EQ(gust.get_start(to), starts[to]);
      if (starts[to] > 0) {
        EXPECT_EQ(gust.get_strength(to, starts[to] - 1), 0.0f);
      }
      // weaker where it comes later, but it reaches all of them
      const float strength = gust.get_strength(to, starts[to]);
      EXPECT_GT(strength, 0.1f);
      EXPECT_EQ(strength == 0.5f, starts[to] == 0);
      EXPECT_EQ(gust.get_strength(to, starts[to] + 39), strength);
      EXPECT_EQ(gust.get_strength(to, starts[to] + 40), 0.0f);
    }
    EXPECT_EQ(gust.get_end(), *std::max_element(starts.begin(), starts.end()) + 40);
  }
}

TEST(Gust, ComesFromEverywhere) {
  std::map<Gust::From, uint32_t> from;
  std::map<uint8_t, uint32_t> places;
  for (uint32_t i = 0; i < 8000; i++) {
    const Gust gust = Gust::make(scramble(i));
    from[gust.from]++;
    places[gust.place]++;
    ASSERT_GE(gust.pace, 8);
    ASSERT_LE(gust.pace, 25);
    ASSERT_GE(gust.length, 30);
    ASSERT_LT(gust.length, 80);
    ASSERT_GE(gust.strength, 0.35f);
    ASSERT_LE(gust.strength, 1.0f);
  }
  EXPECT_EQ(from.size(), 4);
  for (const auto &[_, count] : from)
    EXPECT_NEAR(count, 2000, 200);
  EXPECT_EQ(places.size(), ROW_LENGTH);
  for (const auto &[_, count] : places)
    EXPECT_NEAR(count, 1000, 150);
}

TEST(Candles, ComeAndGoSoftly) {
  Candles candles;
  static uint32_t draws;
  draws = 0;
  RandomNumbers random;
  random.set_source([] { return scramble(++draws); });
  uint32_t now = START;
  auto run = [&](uint32_t duration) {
    float biggest = 0;
    for (uint32_t t = 0; t < duration; t += 10) {
      const float before = candles.get_level(3, SLOT_US, MIN_FADE_US);
      candles.update(now += 10, random);
      biggest = std::max(biggest, std::abs(candles.get_level(3, SLOT_US, MIN_FADE_US) - before));
    }
    return biggest;
  };
  candles.set_draft(0);
  run(1000);
  EXPECT_EQ(candles.get_level(3, SLOT_US, MIN_FADE_US), 1.0f);
  EXPECT_EQ(draws, 0);
  candles.set_on(true);
  EXPECT_LT(run(1000), 0.1f);
  EXPECT_LT(candles.get_level(3, SLOT_US, MIN_FADE_US), 1.0f);
  candles.set_on(false);
  EXPECT_LT(run(1010), 0.1f);
  EXPECT_EQ(candles.get_level(3, SLOT_US, MIN_FADE_US), 1.0f);
  const uint32_t before = draws;
  run(1000);
  EXPECT_EQ(draws, before);
}

/// The tubes of all clicks in the order they come, with their time
static std::vector<std::pair<uint32_t, uint8_t>> count_clicks(Geiger &geiger, const Lit &lit, uint32_t duration, float room = 2.0f) {
  RandomNumbers random;
  std::vector<std::pair<uint32_t, uint8_t>> clicks;
  Levels before;
  before.fill(1.0f);
  for (uint32_t t = 0; t < duration; t += 10) {
    geiger.update(lit, room, START + t, random);
    for (uint8_t tube = 0; tube < TUBE_COUNT; tube++) {
      const float level = geiger.get_level(tube, START + t);
      if (std::abs(level - 1.0f) > std::abs(before[tube] - 1.0f))
        clicks.emplace_back(t, tube);
      before[tube] = level;
    }
  }
  return clicks;
}

TEST(Geiger, ClicksAtRandomLikeADecay) {
  Geiger geiger;
  EXPECT_FALSE(geiger.is_on());
  EXPECT_TRUE(count_clicks(geiger, ALL_LIT, MINUTE).empty());
  geiger.set_on(true);
  geiger.set_rate(60);
  constexpr Lit LIT{true, false, true, true, true, true};
  const auto clicks = count_clicks(geiger, LIT, 200 * MINUTE);
  EXPECT_NEAR(clicks.size(), 12000, 400);
  std::array<uint32_t, TUBE_COUNT> counts{};
  uint32_t short_waits = 0, long_waits = 0;
  for (size_t i = 1; i < clicks.size(); i++) {
    counts[clicks[i].second]++;
    const uint32_t wait = clicks[i].first - clicks[i - 1].first;
    short_waits += wait < 100;
    long_waits += wait >= 3000;
  }
  for (uint8_t tube = 0; tube < TUBE_COUNT; tube++)
    EXPECT_NEAR(counts[tube], LIT[tube] ? 2400 : 0, 200);
  // 1 - e^-0.1 and e^-3 of all
  EXPECT_NEAR(short_waits, 0.095 * clicks.size(), 150);
  EXPECT_NEAR(long_waits, 0.05 * clicks.size(), 100);
}

TEST(Geiger, AFlashIsThereAtOnceAndFades) {
  for (const auto &[room, peak] : {std::pair{5.0f, 2.0f}, std::pair{1.6f, 1.6f}, std::pair{1.49f, 0.3f}}) {
    Geiger geiger;
    geiger.set_on(true);
    // every step clicks, always on the first tube that is lit
    RandomNumbers random;
    random.set_source([] { return 0U; });
    geiger.update({false, true, true}, room, START, random);
    geiger.update({false, true, true}, room, START + 10, random);
    EXPECT_EQ(geiger.get_level(0, START + 10), 1.0f);
    EXPECT_FLOAT_EQ(geiger.get_level(1, START + 10), peak);
    EXPECT_EQ(geiger.get_level(2, START + 10), 1.0f);
    // it fades to its end although no tube is lit any more
    geiger.update({}, room, START + 185, random);
    EXPECT_FLOAT_EQ(geiger.get_level(1, START + 185), 1.0f + (peak - 1.0f) / 4);
    geiger.update({}, room, START + 360, random);
    EXPECT_EQ(geiger.get_level(1, START + 360), 1.0f);
  }
}

TEST(Geiger, FlashesLessWithLessIntensity) {
  for (const auto &[room, peak] : {std::pair{5.0f, 1.0f}, std::pair{1.0f, -0.7f}}) {
    for (const auto &[percent, share] : {std::pair<uint16_t, float>{0, 0.0f}, {30, 0.3f}, {100, 1.0f}, {500, 1.0f}}) {
      Geiger geiger;
      geiger.set_on(true);
      geiger.set_intensity(percent);
      RandomNumbers random;
      random.set_source([] { return 0U; });
      geiger.update(ALL_LIT, room, START, random);
      geiger.update(ALL_LIT, room, START + 10, random);
      EXPECT_FLOAT_EQ(geiger.get_level(0, START + 10), 1.0f + peak * share);
    }
  }
}

static float brightness(const LoopClock &clock, uint8_t tube) { return clock.picture.lit_us[tube] + clock.picture.old_lit_us[tube]; }

TEST(NoiseOnTheClock, TheCandlesAreOnTheTubesAndTheDots) {
  LoopClock clock(12 * 3600);
  clock.display.set_dots_mode(DotsMode::STEADY);
  clock.display.set_candles(true);
  clock.display.set_candles_draft(100);
  std::set<float> dots, tubes;
  clock.run(20000, [&] {
    dots.insert(clock.dots[0]);
    tubes.insert(brightness(clock, 2));
    // the main loop doesn't have to run faster
    ASSERT_FALSE(clock.display.is_animating());
    ASSERT_FALSE(clock.display.is_busy());
    ASSERT_EQ(clock.picture.digits, clock.get_time());
  });
  EXPECT_GT(dots.size(), 100);
  EXPECT_GT(tubes.size(), 100);
  clock.display.set_calibrating(true);
  clock.run(1000, [&] {
    for (uint8_t tube = 0; tube < TUBE_COUNT; tube++)
      ASSERT_EQ(clock.picture.lit_us[tube], SLOT_US);
    ASSERT_EQ(clock.dots[0], 1.0f);
  });
  clock.display.set_calibrating(false);
  clock.display.start_protection(TUBE_COUNT, 8, 1000, clock.now);
  clock.run(500, [&] { ASSERT_EQ(clock.picture.lit_us[0], SLOT_US); });
}

TEST(NoiseOnTheClock, TheFlashesWaitForASteadyPicture) {
  LoopClock clock(12 * 3600);
  clock.display.set_brightness(0.35f);
  clock.display.set_geiger(true);
  clock.display.set_geiger_rate(600);
  const float normal = brightness(clock, 0);
  uint32_t bright = 0;
  auto count = [&] { bright += brightness(clock, 0) > lit_time(0.35f); };
  clock.run(10000, count);
  EXPECT_GT(normal, 0);
  EXPECT_GT(bright, 100);
  for (const bool calibrating : {true, false}) {
    clock.display.set_calibrating(calibrating);
    if (!calibrating)
      clock.display.start_protection(TUBE_COUNT, 8, 10000, clock.now);
    clock.run(400);
    const LitTimes steady = clock.picture.lit_us;
    clock.run(3000, [&] { ASSERT_EQ(clock.picture.lit_us, steady); });
  }
  clock.display.stop_protection(clock.now);
  // not together with a wave
  clock.display.set_geiger(false);
  clock.run(400);
  clock.display.set_ambient(AmbientEffect::GLITCH, true, clock.now);
  clock.display.set_geiger(true);
  clock.run(500, [&] {
    for (uint8_t tube = 0; tube < TUBE_COUNT; tube++)
      ASSERT_LE(brightness(clock, tube), lit_time(0.35f));
  });
}

/// How often each tube has changed. Checks that they don't change together, and that a digit stays for a while.
static std::array<uint32_t, TUBE_COUNT> count_changes(LoopClock &clock, uint32_t duration, uint32_t &together) {
  std::array<uint32_t, TUBE_COUNT> counts{}, last{};
  Digits before = clock.picture.digits;
  clock.run(duration, [&] {
    uint32_t changes = 0;
    for (uint8_t tube = 0; tube < TUBE_COUNT; tube++) {
      if (clock.picture.digits[tube] == before[tube])
        continue;
      if (counts[tube] > 0) {
        ASSERT_GE(clock.now - last[tube], 200);
        ASSERT_LE(clock.now - last[tube], 1420);
      }
      last[tube] = clock.now;
      counts[tube]++;
      changes++;
    }
    together += changes > 1;
    before = clock.picture.digits;
  });
  return counts;
}

TEST(NoiseFace, EveryTubeHasItsOwnTime) {
  LoopClock clock(12 * 3600);
  clock.display.set_digit_effect(Effect::NONE);
  clock.display.set_face(Face::NOISE, clock.now);
  clock.run(1000);
  uint32_t together = 0;
  for (const uint32_t count : count_changes(clock, 100000, together))
    EXPECT_NEAR(count, 125, 20);
  // now and then two of them by chance
  EXPECT_LT(together, 45);
  EXPECT_EQ(clock.dots[0], 0.0f);
}

TEST(NoiseFace, PlaysTheDigitEffectOnEachTubeAlone) {
  for (int i = 1; i < EFFECT_COUNT; i++) {
    const auto effect = static_cast<Effect>(i);
    if (effect_duration(effect) == 0 || effect == Effect::SHIFT_LEFT || effect == Effect::SHIFT_RIGHT || effect == Effect::DECODE ||
        effect == Effect::RUBBER_BAND)
      continue;
    LoopClock clock(12 * 3600);
    clock.display.set_brightness(0.35f);
    clock.display.set_digit_effect(effect);
    clock.display.set_effect_speed(50);
    clock.display.set_face(Face::NOISE, clock.now);
    clock.run(2000);
    uint32_t running = 0, steady = 0, overlapping = 0;
    clock.run(20000, [&] {
      const bool animating = clock.display.is_animating();
      running += animating;
      uint32_t moving = 0;
      for (uint8_t tube = 0; tube < TUBE_COUNT; tube++) {
        ASSERT_LE(clock.picture.digits[tube], 9);
        moving += clock.picture.lit_us[tube] != lit_time(0.35f);
      }
      steady += moving == 0;
      overlapping += moving > 0 && moving < TUBE_COUNT;
      ASSERT_TRUE(animating || moving == 0);
    });
    EXPECT_GT(running, 100) << i;
    // these two only change the digits
    if (effect != Effect::CATHODE_ORDER && effect != Effect::ODOMETER) {
      EXPECT_LT(steady, 1900) << i;
      EXPECT_GT(overlapping, 100) << i;
    }
  }
}

TEST(NoiseFace, WaitsWhileItIsNotVisible) {
  LoopClock clock(12 * 3600);
  clock.display.set_digit_effect(Effect::NONE);
  std::set<Digits> numbers;
  // other digits each time it comes, and not all tubes change at once then
  for (int i = 0; i < 20; i++) {
    clock.display.set_face(Face::NOISE, clock.now);
    clock.run(100);
    numbers.insert(clock.picture.digits);
    uint32_t together = 0;
    count_changes(clock, 1000, together);
    EXPECT_LT(together, 4);
    clock.display.set_face(Face::TIME, clock.now);
    clock.run(5000);
    EXPECT_EQ(clock.picture.digits, clock.get_time());
  }
  EXPECT_EQ(numbers.size(), 20);
  // among the values too
  ASSERT_TRUE(clock.display.show_values("noise", 5000, clock.now));
  clock.run(1500);
  uint32_t together = 0;
  for (const uint32_t count : count_changes(clock, 3000, together))
    EXPECT_GE(count, 1);
}

TEST(NoiseFace, WaitsForTheAnimationsOfAllTubes) {
  LoopClock clock(12 * 3600);
  clock.display.set_digit_effect(Effect::NONE);
  clock.display.set_face(Face::NOISE, clock.now);
  clock.run(3000);
  // the tubes have to know where they stop
  clock.display.set_wake_animation(SwitchAnimation::SLOT_MACHINE);
  clock.display.set_awake(false, clock.now);
  clock.run(3000);
  clock.display.set_awake(true, clock.now);
  clock.run(switch_duration(SwitchAnimation::SLOT_MACHINE) - 10);
  uint32_t together = 0;
  count_changes(clock, 1000, together);
  EXPECT_LT(together, 4);
  // back from the time, with an effect of the whole display
  clock.display.set_display_effect(Effect::SHIFT_LEFT);
  clock.display.set_face(Face::TIME, clock.now);
  clock.run(2000);
  clock.display.set_face(Face::NOISE, clock.now);
  clock.run(650);
  together = 0;
  count_changes(clock, 1000, together);
  EXPECT_LT(together, 4);
}

TEST(NoiseFace, UsesAllDigitsAndTheRandomSource) {
  std::array<uint32_t, 10> counts{};
  LoopClock clock(12 * 3600);
  clock.display.set_face(Face::NOISE, clock.now);
  for (int second = 0; second < 2000; second++) {
    clock.run(1000);
    for (const uint8_t digit : clock.picture.digits)
      counts.at(digit)++;
  }
  for (const uint32_t count : counts)
    EXPECT_NEAR(count, 1200, 180);
  // with a 0 each time, a digit goes up by one every 200 ms
  clock.display.set_digit_effect(Effect::NONE);
  clock.display.set_random_source([] { return 0U; });
  clock.run(2000);
  const Digits before = clock.picture.digits;
  clock.run(1000);
  for (uint8_t tube = 0; tube < TUBE_COUNT; tube++)
    EXPECT_EQ(clock.picture.digits[tube], (before[tube] + 5) % 10);
}

TEST(ShowRandom, RollsAndShowsTheNumberForAWhile) {
  LoopClock clock(12 * 3600);
  std::array<uint32_t, 7> counts{};
  for (int i = 0; i < 6000; i++) {
    const auto number = clock.display.show_random(1, 6, 0, clock.now);
    ASSERT_TRUE(number.has_value() && *number >= 1 && *number <= 6);
    counts[*number]++;
  }
  for (int number = 1; number <= 6; number++)
    EXPECT_NEAR(counts[number], 1000, 120) << number;
  // it also rolls if it is the same number again
  for (int i = 0; i < 2; i++) {
    ASSERT_EQ(clock.display.show_random(42, 42, 2000, clock.now), 42);
    std::set<uint8_t> seen;
    clock.run(1000, [&] { seen.insert(clock.picture.digits[5]); });
    EXPECT_GT(seen.size(), 3);
  }
  clock.run(1500);
  EXPECT_EQ(clock.picture.digits, number_digits(42, 1));
  EXPECT_EQ(clock.dots[0], 0.0f);
  EXPECT_TRUE(clock.display.is_busy());
  clock.run(3000);
  EXPECT_EQ(clock.picture.digits, clock.get_time());
}

TEST(ShowRandom, RefusesWhatIsNotPossible) {
  ClockDisplay display;
  EXPECT_FALSE(display.show_random(-1, 6, 0, 0));
  EXPECT_FALSE(display.show_random(7, 6, 0, 0));
  EXPECT_FALSE(display.show_random(0, 1000000, 0, 0));
  EXPECT_TRUE(display.show_random(0, 999999, 0, 0));
}

TEST(ShowRandom, DrawsAgainWhatWouldNotBeFair) {
  ClockDisplay display;
  static uint32_t draws;
  draws = 0;
  // UINT32_MAX % 6 is 3, so the last ones are left out
  display.set_random_source([] { return ++draws < 3 ? UINT32_MAX : 4U; });
  EXPECT_EQ(display.show_random(1, 6, 0, 0), 5);
  EXPECT_EQ(draws, 3);
}
