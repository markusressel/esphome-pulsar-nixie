#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "effects.h"

// What is made of the noise of the chip: candles, a Geiger counter and random digits. No hardware access, so that it can be tested on the PC. The reasons for the model: docs/development/effects.md.
namespace esphome::nixie_tubes {

/// Random numbers with 32 bits
class RandomNumbers {
 public:
  /// The noise of the chip. Without it they only look random and are always the same, for the tests.
  void set_source(uint32_t (*source)()) { this->source_ = source; }
  uint32_t next() { return this->source_ != nullptr ? this->source_() : scramble(++this->counter_ * 0x9E3779B9U); }

 protected:
  uint32_t (*source_)(){nullptr};
  uint32_t counter_{0};
};

/// Cuts the time into steps of the same length, however often the main loop runs
class StepClock {
 public:
  static constexpr uint32_t STEP_MS = 10;
  /// How many steps are over since the last call. None after a long gap: nobody has seen what was in it.
  uint32_t take(uint32_t now) {
    const uint32_t elapsed = now - this->last_;
    if (elapsed >= MAX_GAP_MS) {
      this->last_ = now;
      return 0;
    }
    const uint32_t steps = elapsed / STEP_MS;
    this->last_ += steps * STEP_MS;
    return steps;
  }

 protected:
  static constexpr uint32_t MAX_GAP_MS = 250;
  uint32_t last_{0};
};

/// The tubes and dots as one row from left to right: there is a dot after every second tube
constexpr uint32_t ROW_LENGTH = TUBE_COUNT + DOT_COUNT;
/// The place of a tube in it, or of TUBE_COUNT + a dot
constexpr uint32_t row_place(uint32_t light) { return light < TUBE_COUNT ? light + light / 2 : 2 + 3 * (light - TUBE_COUNT); }

/// A draft that blows over the row. Times are in steps of StepClock.
struct Gust {
  enum class From : uint8_t { LEFT, RIGHT, FRONT, ONE_PLACE };
  From from;
  /// Where ONE_PLACE hits the row. It spreads from there to both sides, like a curtain that opens.
  uint8_t place;
  /// From one place to the next
  uint8_t pace;
  /// How long it blows on each place
  uint8_t length;
  float strength;

  /// Everything about it is random, `noise` has 32 random bits
  static constexpr Gust make(uint32_t noise) {
    const uint32_t other = scramble(noise);
    return {static_cast<From>(noise >> 30), static_cast<uint8_t>((noise >> 24) % ROW_LENGTH), static_cast<uint8_t>(8 + other % 18),
            static_cast<uint8_t>(30 + (other >> 16) % 50), 0.35f + 0.65f * ((noise & 0xFFFF) / 65536.0f)};
  }
  constexpr uint32_t get_distance(uint32_t to) const {
    switch (this->from) {
      case From::LEFT:
        return to;
      case From::RIGHT:
        return ROW_LENGTH - 1 - to;
      case From::FRONT:
        return 0;
      default:
        return to > this->place ? to - this->place : this->place - to;
    }
  }
  /// When it reaches a place
  constexpr uint32_t get_start(uint32_t to) const { return this->get_distance(to) * this->pace; }
  /// When it is over on all of them
  constexpr uint32_t get_end() const { return std::max(this->get_start(0), this->get_start(ROW_LENGTH - 1)) + this->length; }
  /// How hard it blows on a place, `elapsed` steps after its start. It gets weaker on its way, above all if it spreads.
  constexpr float get_strength(uint32_t to, uint32_t elapsed) const {
    if (elapsed < this->get_start(to) || elapsed >= this->get_start(to) + this->length)
      return 0.0f;
    return this->strength * (1.0f - (this->from == From::ONE_PLACE ? 0.1f : 0.04f) * this->get_distance(to));
  }
};

/// Every tube and every dot is a candle, and all of them stand in a row in the same room. A flame burns steadily in still air. A draft
/// runs over them, see Gust: each one ducks, wavers and rises again. Now and then one of them wavers alone. Everything is slow and
/// soft: the neon follows at once, so what is a lively flame on a wick looks like a bad contact in a tube.
class Candles {
 public:
  /// The light comes and goes softly
  void set_on(bool on) { this->on_ = on; }
  /// How far the light moves, from 0 (not at all) to 100 %
  void set_intensity(uint16_t percent) { this->contrast_ = std::min<uint16_t>(percent, 100) / 100.0f * MAX_CONTRAST; }
  /// How often a draft comes, from 0 to 100 %
  void set_draft(uint16_t percent) { this->draft_ = std::min<uint16_t>(percent, 100) / 100.0f; }
  /// Call it all the time
  void update(uint32_t now, RandomNumbers &random) {
    for (uint32_t steps = this->clock_.take(now); steps > 0 && this->is_visible_(); steps--)
      this->step_(random.next());
  }
  /// The light of a tube, or of TUBE_COUNT + a dot, compared to its normal one, `lit_us`: from DARKEST to 1. On a dark
  /// display the flames move less, so that they never get below the shortest pulse, `min_us`.
  float get_level(uint8_t light, float lit_us, uint16_t min_us) const {
    const float room = std::clamp((1.0f - min_us / std::max(lit_us, 1.0f)) / (1.0f - DARKEST), 0.0f, 1.0f);
    return 1.0f - this->mix_ * room * (1.0f - this->flames_[light].light);
  }

 protected:
  struct Flame {
    /// The air around it. It takes a moment to start and longer to calm down.
    float wind;
    /// Slowly up and down
    float drift;
    /// It wavers: a swing that noise pushes, so no two are the same. About -2 to 2.
    float swing, speed;
    /// How far the air pushes it down
    float duck;
    /// It wavers without a draft, from 0 to 1
    float restless;
    float light{1.0f};
  };

  bool is_visible_() const { return this->on_ || this->mix_ > 0.0f; }
  /// One random number is enough for a step: scramble() makes others of it that look independent
  void step_(uint32_t noise) {
    this->mix_ = this->on_ ? std::min(this->mix_ + MIX_STEP, 1.0f) : std::max(this->mix_ - MIX_STEP, 0.0f);
    if (this->gust_elapsed_ < this->gust_.get_end()) {
      this->gust_elapsed_++;
    } else if (is_likely_(noise, this->draft_ * MAX_GUSTS)) {
      this->gust_ = Gust::make(scramble(noise));
      this->gust_elapsed_ = 0;
    }
    for (uint32_t light = 0; light < ROW_LENGTH; light++)
      this->step_flame_(light, light_seed(noise, light));
  }
  void step_flame_(uint32_t light_index, uint32_t noise) {
    Flame &flame = this->flames_[light_index];
    const uint32_t place = row_place(light_index);
    const float gust = this->gust_.get_strength(place, this->gust_elapsed_) * GUST_STRENGTH;
    flame.wind += (gust - flame.wind) * (gust > 0.0f ? GUST_RISE : GUST_FALL);
    const uint32_t other = scramble(noise);
    flame.restless -= flame.restless * RESTLESS_FALL;
    if (is_likely_(other, RESTLESS))
      flame.restless = 0.2f + 0.3f * part_(scramble(other));
    flame.drift += DRIFT_NOISE * normal_(noise) - flame.drift * DRIFT_FALL;
    // each flame has its own pace, about 1.2 to 1.8 times per second
    const float pace = 0.075f + 0.04f * (place * 3 % ROW_LENGTH) / (ROW_LENGTH - 1);
    flame.speed += 0.35f * normal_(noise >> 16) - pace * (flame.swing + 0.8f * flame.speed);
    flame.swing += pace * flame.speed;
    const float unrest = flame.wind + flame.restless;
    flame.duck += (0.35f * unrest - flame.duck) * DUCK_RISE;
    const float light = CALM + flame.drift - flame.duck + (0.01f + 0.08f * unrest) * flame.swing;
    // The power stretches the dark part more than the bright one, about like the eye sees it. A sum would cut off the dips.
    const float stretched = std::pow(std::clamp(light / BRIGHT, 0.01f, 1.0f), this->contrast_);
    flame.light += (std::max(stretched, DARKEST) - flame.light) * SOFTNESS;
  }
  /// The chance is per step
  static bool is_likely_(uint32_t noise, float chance) { return (noise >> 8) < chance * (1U << 24); }
  /// From 0 up to 1, of the lower 16 bits
  static float part_(uint32_t noise) { return (noise & 0xFFFF) / 65536.0f; }
  /// About a normal distribution around 0 with a deviation of 1, of the lower 16 bits: how many of them are set
  static float normal_(uint32_t noise) { return (std::popcount(noise & 0xFFFF) - 8) / 2.0f; }

  // everything per step of 10 ms
  static constexpr float MIX_STEP = 0.01f;
  /// With 100 % draft: after 2.2 s on average, from the end of the last one on
  static constexpr float MAX_GUSTS = 0.0045f;
  static constexpr float GUST_RISE = 0.05f;
  static constexpr float GUST_FALL = 0.01f;
  /// For each flame: about every 20 s
  static constexpr float RESTLESS = 0.0005f;
  static constexpr float RESTLESS_FALL = 0.006f;
  static constexpr float DRIFT_NOISE = 0.0045f;
  static constexpr float DRIFT_FALL = 0.005f;
  static constexpr float DUCK_RISE = 0.08f;
  /// Takes away everything that is fast enough to look like a flicker
  static constexpr float SOFTNESS = 0.1f;
  static constexpr float GUST_STRENGTH = 0.85f;
  /// A steady flame, and the brightest one. Never above the normal light, so that it looks the same at every brightness of the tubes.
  static constexpr float CALM = 0.86f;
  static constexpr float BRIGHT = 0.95f;
  static constexpr float DARKEST = 0.08f;
  static constexpr float MAX_CONTRAST = 5.0f;

  StepClock clock_;
  bool on_{false};
  float draft_{0.25f};
  float contrast_{0.8f * MAX_CONTRAST};
  /// How much of the candles is visible, from 0 to 1
  float mix_{0.0f};
  Gust gust_{};
  uint32_t gust_elapsed_{0};
  std::array<Flame, ROW_LENGTH> flames_{};
};

/// Flashes at random times on random tubes, like the clicks of a Geiger counter. Each step has the same chance, whatever was before:
/// that is what radioactive decay does. So sometimes there are three at once, and sometimes nothing for long.
class Geiger {
 public:
  void set_on(bool on) { this->on_ = on; }
  /// Clicks per minute on average, for the whole clock
  void set_rate(uint16_t per_minute) { this->rate_ = std::min(per_minute, MAX_RATE); }
  /// How bright a flash is, from 0 (not visible) to 100 %
  void set_intensity(uint16_t percent) { this->intensity_ = std::min<uint16_t>(percent, 100) / 100.0f; }
  bool is_on() const { return this->on_; }
  /// Call it all the time. New flashes only come on the tubes that are `lit`. `room` is how many times brighter a tube can get.
  void update(const std::array<bool, TUBE_COUNT> &lit, float room, uint32_t now, RandomNumbers &random) {
    for (Flash &flash : this->flashes_)
      flash.running = flash.running && now - flash.start < FLASH_MS;
    const uint32_t lit_count = std::count(lit.begin(), lit.end(), true);
    for (uint32_t steps = this->clock_.take(now); steps > 0; steps--) {
      if (!this->on_ || lit_count == 0 || random.next() >= this->rate_ * CHANCE)
        continue;
      uint32_t place = random.next() % lit_count;
      for (uint8_t tube = 0; tube < TUBE_COUNT; tube++) {
        if (lit[tube] && place-- == 0)
          this->flashes_[tube] = {true, now, room < MIN_ROOM ? DARK : std::min(room, BRIGHT)};
      }
    }
  }
  /// The light of a tube compared to its normal one: there at once, and softly back
  float get_level(uint8_t tube, uint32_t now) const {
    const Flash &flash = this->flashes_[tube];
    if (!flash.running)
      return 1.0f;
    const float left = 1.0f - static_cast<float>(now - flash.start) / FLASH_MS;
    return 1.0f + (flash.peak - 1.0f) * this->intensity_ * left * left;
  }

 protected:
  struct Flash {
    bool running;
    uint32_t start;
    float peak;
  };
  static constexpr uint16_t MAX_RATE = 600;
  /// Of one click per minute in a step, of 2^32
  static constexpr uint32_t CHANCE = (1ULL << 32) * StepClock::STEP_MS / 60000;
  static constexpr uint32_t FLASH_MS = 350;
  // like the glints in ambient.h
  static constexpr float BRIGHT = 2.0f;
  static constexpr float DARK = 0.3f;
  static constexpr float MIN_ROOM = 1.5f;

  StepClock clock_;
  bool on_{false};
  uint16_t rate_{60};
  float intensity_{1.0f};
  std::array<Flash, TUBE_COUNT> flashes_{};
};

/// Random digits for the noise face. Every tube has its own time and its own digit effect, so they never change in step.
class NoiseDigits {
 public:
  const Digits &get_digits() const { return this->digits_; }
  void set_speed(uint16_t percent) {
    for (Animation &animation : this->animations_)
      animation.set_speed(percent);
  }
  /// New digits on all tubes at once, while nobody sees them
  void draw(uint32_t now, RandomNumbers &random) {
    for (uint8_t tube = 0; tube < TUBE_COUNT; tube++)
      this->set_(tube, random.next() % 10, Effect::NONE, now, random);
  }
  /// They stay as they are, and the time until the next change starts again
  void pause(uint32_t now) {
    this->starts_.fill(now);
    for (Animation &animation : this->animations_)
      animation.finish();
  }
  /// Call it all the time while they are visible
  void update(Effect effect, uint32_t now, RandomNumbers &random) {
    for (uint8_t tube = 0; tube < TUBE_COUNT; tube++) {
      if (now - this->starts_[tube] >= this->waits_[tube]) {
        // always another one: a change that nobody sees would be a gap
        this->set_(tube, (this->digits_[tube] + 1 + random.next() % 9) % 10, effect, now, random);
      }
    }
  }
  TubePicture get_picture(uint32_t now) {
    TubePicture out;
    for (uint8_t tube = 0; tube < TUBE_COUNT; tube++) {
      out.digits[tube] = this->animations_[tube].update(now)[tube];
      const Fading own = this->animations_[tube].get_fading(now);
      out.fading.levels[tube] = own.levels[tube];
      out.fading.shares[tube] = own.shares[tube];
      out.fading.old_digits[tube] = own.old_digits[tube];
      out.fading.glow[tube] = own.glow[tube];
    }
    return out;
  }
  bool is_running() const {
    return std::any_of(this->animations_.begin(), this->animations_.end(), [](const Animation &animation) { return animation.is_running(); });
  }

 protected:
  void set_(uint8_t tube, uint8_t digit, Effect effect, uint32_t now, RandomNumbers &random) {
    this->digits_[tube] = digit;
    // the others stay dark in it, so the effect is only on this one
    Digits target = all_tubes(BLANK);
    target[tube] = digit;
    Animation &animation = this->animations_[tube];
    this->starts_[tube] = now;
    // from the end of the effect on, so that every digit can be seen
    this->waits_[tube] = animation.get_duration_to(target, effect) + MIN_WAIT_MS + random.next() % (MAX_WAIT_MS - MIN_WAIT_MS + 1);
    animation.show(target, effect, now);
  }

  static constexpr uint32_t MIN_WAIT_MS = 200;
  static constexpr uint32_t MAX_WAIT_MS = 1400;

  Digits digits_{};
  std::array<Animation, TUBE_COUNT> animations_{};
  std::array<uint32_t, TUBE_COUNT> starts_{};
  std::array<uint32_t, TUBE_COUNT> waits_{};
};

}  // namespace esphome::nixie_tubes
