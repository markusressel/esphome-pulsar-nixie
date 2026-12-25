#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

#include "effects.h"

// Now and then something happens to the brightness of the steady picture, never to its digits. No hardware access, so that it can be
// tested on the PC. The reasons for the rules: docs/development/effects.md.
namespace esphome::nixie_tubes {

enum class AmbientEffect : uint8_t {
  WAVE,    // a pulse runs over the tubes: darker, brighter, normal
  GLINTS,  // some tubes in no order get brighter one after the other, and settle
  GLITCH,  // some tubes flicker like from a bad contact, each with its own start and length
};

/// In the order of the options in clock.yaml
enum class WaveDirection : uint8_t {
  LEFT_TO_RIGHT,
  RIGHT_TO_LEFT,
  FROM_CENTER,  // two pulses, one to each side
  TO_CENTER,
};

class Ambient {
 public:
  /// Switched on it plays at once, unless it can't at that moment
  void set(AmbientEffect effect, bool on, uint32_t now) {
    const auto index = static_cast<size_t>(effect);
    if (on == this->timers_[index].on)
      return;
    this->timers_[index] = {on, on, now, 0};
    if (this->effect_ == effect)
      this->running_ = false;
  }
  /// How fast it plays, not how often. A new speed plays it once at once, even while it is off: so you can try it out.
  void set_speed(AmbientEffect effect, uint16_t percent, uint32_t now) {
    const auto index = static_cast<size_t>(effect);
    if (percent == this->percents_[index])
      return;
    this->percents_[index] = percent;
    this->play_once_(effect, now);
  }
  /// How long it takes on average from one start to the next. A new one doesn't play it.
  void set_interval(AmbientEffect effect, uint16_t seconds, uint32_t now) {
    const auto index = static_cast<size_t>(effect);
    if (seconds == this->intervals_s_[index])
      return;
    this->intervals_s_[index] = seconds;
    if (!this->timers_[index].once)
      this->schedule_(index, now);
  }
  /// A new direction plays the wave once, too
  void set_wave_direction(WaveDirection direction, uint32_t now) {
    if (direction == this->wave_direction_)
      return;
    this->wave_direction_ = direction;
    this->play_once_(AmbientEffect::WAVE, now);
  }
  /// Call it instead of play() while nothing can play. Ends what is running. What is due meanwhile is left out: otherwise all of
  /// them would come right after every pause.
  void pause(uint32_t now) {
    this->end_(now);
    for (size_t index = 0; index < this->timers_.size(); index++) {
      if (this->is_due_(index, now))
        this->schedule_(index, now);
    }
  }
  /// Call it all the time. At least one tube has to be `lit`. `room` is how many times brighter a tube can get.
  void play(const std::array<bool, TUBE_COUNT> &lit, float room, uint32_t now) {
    if (this->running_) {
      if (this->get_elapsed_(now) < this->duration_)
        return;
      this->end_(now);
    }
    if (this->resting_ && now - this->rest_start_ >= REST_MS)
      this->resting_ = false;
    size_t next = this->timers_.size();
    for (size_t index = 0; index < this->timers_.size(); index++) {
      if (this->is_due_(index, now) && (this->timers_[index].once || !this->resting_) &&
          (next == this->timers_.size() || this->is_before_(index, next, now)))
        next = index;
    }
    if (next == this->timers_.size())
      return;
    this->schedule_(next, now);
    this->start_effect_(static_cast<AmbientEffect>(next), lit, room, now);
  }
  /// Whether play() or pause() has something to do
  bool is_active() const {
    return this->running_ || std::any_of(this->timers_.begin(), this->timers_.end(), [](const Timer &timer) { return timer.on || timer.once; });
  }
  bool is_running() const { return this->running_; }
  /// The light of a tube compared to its normal one: below 1 is darker, above 1 is brighter
  float get_level(uint8_t tube, uint32_t now) const {
    if (!this->running_)
      return 1.0f;
    const uint32_t elapsed = this->get_elapsed_(now);
    if (this->effect_ == AmbientEffect::WAVE) {
      const uint32_t start = this->get_wave_start_(tube);
      if (elapsed < start || elapsed - start >= WAVE_TUBE_MS)
        return 1.0f;
      const float half = 2.0f * (elapsed - start) / WAVE_TUBE_MS;
      return half < 1.0f ? 1.0f + (WAVE_DARK - 1.0f) * bump_(half) : 1.0f + (this->peak_ - 1.0f) * bump_(half - 1.0f);
    }
    const uint32_t place = std::find(this->tubes_.begin(), this->tubes_.begin() + this->tube_count_, tube) - this->tubes_.begin();
    if (place == this->tube_count_)
      return 1.0f;
    if (this->effect_ == AmbientEffect::GLITCH) {
      const Flicker &flicker = this->flickers_[place];
      return elapsed < flicker.start ? 1.0f : flicker_level(flicker.seed, elapsed - flicker.start, flicker.duration, false);
    }
    const uint32_t start = place * GLINT_STEP_MS;
    return elapsed < start ? 1.0f : 1.0f + (this->peak_ - 1.0f) * glint_light(elapsed - start);
  }

 protected:
  struct Timer {
    bool on;
    /// Plays one time, also when it is off, and without a rest before: somebody wants to see it now
    bool once;
    /// Since the last time it played or was left out. Never older than the longest wait, so the wrap-around doesn't matter.
    uint32_t start;
    uint32_t wait;
  };
  struct Range {
    uint32_t min, max;
  };
  struct Flicker {
    uint32_t start;
    uint32_t duration;
    uint32_t seed;
  };

  void play_once_(AmbientEffect effect, uint32_t now) {
    Timer &timer = this->timers_[static_cast<size_t>(effect)];
    timer = {timer.on, true, now, 0};
    if (this->effect_ == effect)
      this->running_ = false;
  }
  /// When the wave gets to a tube
  uint32_t get_wave_start_(uint32_t tube) const {
    const uint32_t mirrored = TUBE_COUNT - 1 - tube;
    switch (this->wave_direction_) {
      case WaveDirection::RIGHT_TO_LEFT:
        return mirrored * WAVE_STEP_MS;
      case WaveDirection::FROM_CENTER:
        return (std::max(tube, mirrored) - TUBE_COUNT / 2) * WAVE_CENTER_STEP_MS;
      case WaveDirection::TO_CENTER:
        return std::min(tube, mirrored) * WAVE_CENTER_STEP_MS;
      default:
        return tube * WAVE_STEP_MS;
    }
  }
  void end_(uint32_t now) {
    this->running_ = false;
    this->resting_ = true;
    this->rest_start_ = now;
  }
  /// Which one of two that are due comes first. Not always the same one, otherwise the others could wait forever.
  bool is_before_(size_t index, size_t other, uint32_t now) const {
    const Timer &a = this->timers_[index], &b = this->timers_[other];
    return a.once != b.once ? a.once : now - a.start - a.wait > now - b.start - b.wait;
  }
  bool is_due_(size_t index, uint32_t now) const {
    const Timer &timer = this->timers_[index];
    return (timer.on || timer.once) && now - timer.start >= timer.wait;
  }
  /// After half of the interval to one and a half
  void schedule_(size_t index, uint32_t now) {
    const uint32_t half_ms = this->intervals_s_[index] * 500U;
    this->timers_[index] = {this->timers_[index].on, false, now, this->random_({half_ms, 3 * half_ms}, now)};
  }
  /// Of the running effect, at normal speed
  uint32_t get_elapsed_(uint32_t now) const {
    Speed speed;
    speed.set_percent(this->percents_[static_cast<size_t>(this->effect_)]);
    return speed.to_normal(now - this->start_);
  }
  void start_effect_(AmbientEffect effect, const std::array<bool, TUBE_COUNT> &lit, float room, uint32_t now) {
    this->effect_ = effect;
    this->running_ = true;
    this->start_ = now;
    this->peak_ = std::min(room, BRIGHT);
    if (effect == AmbientEffect::WAVE) {
      // the last tube is at one of the ends or in the center
      this->duration_ = std::max({this->get_wave_start_(0), this->get_wave_start_(TUBE_COUNT / 2), this->get_wave_start_(TUBE_COUNT - 1)}) + WAVE_TUBE_MS;
      return;
    }
    if (effect == AmbientEffect::GLITCH) {
      this->choose_tubes_(lit, this->random_(GLITCH_TUBES, now), now);
      this->duration_ = 0;
      uint32_t start_of_tube = 0;
      for (uint32_t place = 0; place < this->tube_count_; place++) {
        this->flickers_[place] = {start_of_tube, this->random_(GLITCH_TUBE_MS, now), this->random_({0, UINT32_MAX - 1}, now)};
        this->duration_ = std::max(this->duration_, start_of_tube + this->flickers_[place].duration);
        start_of_tube += this->random_(GLITCH_STEP_MS, now);
      }
      return;
    }
    this->choose_tubes_(lit, this->random_(GLINT_TUBES, now), now);
    this->duration_ = (this->tube_count_ - 1) * GLINT_STEP_MS + GLINT_TUBE_MS;
    if (room < MIN_ROOM)
      this->peak_ = GLINT_DARK;
  }
  /// Up to `count` of the lit tubes, in random order
  void choose_tubes_(const std::array<bool, TUBE_COUNT> &lit, uint32_t count, uint32_t now) {
    uint32_t lit_count = 0;
    for (uint8_t tube = 0; tube < TUBE_COUNT; tube++) {
      if (lit[tube])
        this->tubes_[lit_count++] = tube;
    }
    this->tube_count_ = std::min(count, lit_count);
    for (uint32_t place = 0; place < this->tube_count_; place++)
      std::swap(this->tubes_[place], this->tubes_[this->random_({place, lit_count - 1}, now)]);
  }
  uint32_t random_(const Range &range, uint32_t now) {
    return range.min + scramble(now ^ ++this->counter_ * 0x9E3779B9U) % (range.max - range.min + 1);
  }
  /// From 0 up to 1 and back
  static float bump_(float x) { return 4.0f * x * (1.0f - x); }

  static constexpr size_t EFFECT_COUNT = 3;
  /// Nothing starts by itself so soon after another effect or a pause
  static constexpr uint32_t REST_MS = 5000;
  /// Between the starts of two tubes, and how long each one takes
  static constexpr uint32_t WAVE_STEP_MS = 120;
  /// Longer, as there are only three steps: otherwise all tubes would seem to change together
  static constexpr uint32_t WAVE_CENTER_STEP_MS = 200;
  static constexpr uint32_t WAVE_TUBE_MS = 400;
  static constexpr float WAVE_DARK = 0.4f;
  /// How many tubes, if enough are lit
  static constexpr Range GLINT_TUBES{3, 5};
  static constexpr float GLINT_DARK = 0.3f;
  /// How many tubes, if enough are lit, between the starts of two, and how long each one takes: they can overlap
  static constexpr Range GLITCH_TUBES{2, 3};
  static constexpr Range GLITCH_STEP_MS{200, 600};
  static constexpr Range GLITCH_TUBE_MS{500, 900};
  /// At most
  static constexpr float BRIGHT = 2.0f;
  /// With less room nobody would see that a tube gets brighter
  static constexpr float MIN_ROOM = 1.5f;

  std::array<Timer, EFFECT_COUNT> timers_{};
  std::array<uint16_t, EFFECT_COUNT> percents_{100, 100, 100};
  std::array<uint16_t, EFFECT_COUNT> intervals_s_{30, 30, 180};
  WaveDirection wave_direction_{WaveDirection::LEFT_TO_RIGHT};
  uint32_t counter_{0};
  bool running_{false};
  bool resting_{false};
  uint32_t rest_start_{0};
  // the rest is about the running effect
  AmbientEffect effect_{AmbientEffect::WAVE};
  uint32_t start_{0};
  /// At normal speed
  uint32_t duration_{0};
  /// The most light, or the least one of dark glints
  float peak_{1.0f};
  /// The tubes of the glints or the glitch, in their order
  std::array<uint8_t, TUBE_COUNT> tubes_{};
  uint8_t tube_count_{0};
  /// Of the glitch, in the order of the tubes
  std::array<Flicker, GLITCH_TUBES.max> flickers_{};
};

}  // namespace esphome::nixie_tubes
