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
  WAVE,    // a pulse runs over the tubes from the left: darker, brighter, normal
  GLINTS,  // one tube jumps to more or less light, and settles
  GLITCH,  // one tube flickers like a bad contact
};

class Ambient {
 public:
  /// Switched on it plays at once, unless it can't at that moment
  void set(AmbientEffect effect, bool on, uint32_t now) {
    const auto index = static_cast<size_t>(effect);
    if (on == this->timers_[index].on)
      return;
    this->timers_[index] = {on, now, 0};
    if (this->effect_ == effect)
      this->running_ = false;
  }
  /// Call it instead of play() while nothing can play. Ends what is running. What is due meanwhile is left out: otherwise all of
  /// them would come right after every pause.
  void pause(uint32_t now) {
    this->running_ = false;
    for (size_t index = 0; index < this->timers_.size(); index++) {
      if (this->is_due_(index, now))
        this->schedule_(index, now);
    }
  }
  /// Call it all the time. At least one tube has to be `lit`. `room` is how many times brighter a tube can get.
  void play(const std::array<bool, TUBE_COUNT> &lit, float room, uint32_t now) {
    if (this->running_ && now - this->start_ < this->duration_)
      return;
    this->running_ = false;
    for (size_t index = 0; index < this->timers_.size() && !this->running_; index++) {
      if (!this->is_due_(index, now))
        continue;
      this->schedule_(index, now);
      this->start_effect_(static_cast<AmbientEffect>(index), lit, room, now);
    }
  }
  bool is_any_on() const {
    return std::any_of(this->timers_.begin(), this->timers_.end(), [](const Timer &timer) { return timer.on; });
  }
  bool is_running() const { return this->running_; }
  /// The light of a tube compared to its normal one: below 1 is darker, above 1 is brighter
  float get_level(uint8_t tube, uint32_t now) const {
    if (!this->running_)
      return 1.0f;
    const uint32_t elapsed = now - this->start_;
    if (this->effect_ == AmbientEffect::WAVE) {
      const uint32_t start = tube * WAVE_STEP_MS;
      if (elapsed < start || elapsed - start >= WAVE_TUBE_MS)
        return 1.0f;
      const float half = 2.0f * (elapsed - start) / WAVE_TUBE_MS;
      return half < 1.0f ? 1.0f + (WAVE_DARK - 1.0f) * bump_(half) : 1.0f + (this->peak_ - 1.0f) * bump_(half - 1.0f);
    }
    if (tube != this->tube_)
      return 1.0f;
    if (this->effect_ == AmbientEffect::GLITCH)
      return flicker_level(this->seed_, elapsed, false);
    const float left = 1.0f - static_cast<float>(elapsed) / this->duration_;
    return 1.0f + (this->peak_ - 1.0f) * left * left;
  }

 protected:
  struct Timer {
    bool on;
    /// Since the last time it played or was left out. Never older than the longest wait, so the wrap-around doesn't matter.
    uint32_t start;
    uint32_t wait;
  };
  struct Range {
    uint32_t min, max;
  };

  bool is_due_(size_t index, uint32_t now) const {
    const Timer &timer = this->timers_[index];
    return timer.on && now - timer.start >= timer.wait;
  }
  void schedule_(size_t index, uint32_t now) { this->timers_[index] = {true, now, this->random_(WAITS_MS[index], now)}; }
  void start_effect_(AmbientEffect effect, const std::array<bool, TUBE_COUNT> &lit, float room, uint32_t now) {
    this->effect_ = effect;
    this->running_ = true;
    this->start_ = now;
    this->peak_ = std::min(room, BRIGHT);
    if (effect == AmbientEffect::WAVE) {
      this->duration_ = (TUBE_COUNT - 1) * WAVE_STEP_MS + WAVE_TUBE_MS;
      return;
    }
    uint32_t skipped = this->random_({0, static_cast<uint32_t>(std::count(lit.begin(), lit.end(), true)) - 1}, now);
    this->tube_ = std::find_if(lit.begin(), lit.end(), [&skipped](bool is_lit) { return is_lit && skipped-- == 0; }) - lit.begin();
    if (effect == AmbientEffect::GLITCH) {
      this->seed_ = this->random_({0, UINT32_MAX - 1}, now);
      this->duration_ = flicker_duration(this->seed_);
      return;
    }
    this->duration_ = this->random_({200, 400}, now);
    if (room < MIN_ROOM || this->random_({0, 1}, now) == 0)
      this->peak_ = GLINT_DARK;
  }
  uint32_t random_(const Range &range, uint32_t now) {
    return range.min + scramble(now ^ ++this->counter_ * 0x9E3779B9U) % (range.max - range.min + 1);
  }
  /// From 0 up to 1 and back
  static float bump_(float x) { return 4.0f * x * (1.0f - x); }

  /// From one start to the next, in the order of the enum
  static constexpr std::array<Range, 3> WAITS_MS{{{20000, 40000}, {5000, 20000}, {60000, 300000}}};
  /// Between the starts of two tubes, and how long each one takes
  static constexpr uint32_t WAVE_STEP_MS = 120;
  static constexpr uint32_t WAVE_TUBE_MS = 400;
  static constexpr float WAVE_DARK = 0.4f;
  static constexpr float GLINT_DARK = 0.3f;
  /// At most
  static constexpr float BRIGHT = 2.0f;
  /// With less room nobody would see that a tube gets brighter
  static constexpr float MIN_ROOM = 1.5f;

  std::array<Timer, WAITS_MS.size()> timers_{};
  uint32_t counter_{0};
  bool running_{false};
  // the rest is about the running effect
  AmbientEffect effect_{AmbientEffect::WAVE};
  uint32_t start_{0};
  uint32_t duration_{0};
  /// The most light, or the least one of a dark glint
  float peak_{1.0f};
  uint8_t tube_{0};
  uint32_t seed_{0};
};

}  // namespace esphome::nixie_tubes
