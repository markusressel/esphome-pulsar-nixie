#pragma once

#include <array>
#include <cstdint>

#include "tube_frame.h"

// What the tubes show over time, with the timings of the original firmware. No hardware access, so that it can be
// tested on the PC. Addresses of the original functions: docs/original-firmware.md.
namespace esphome::nixie_tubes {

constexpr Digits all_tubes(uint8_t digit) { return {digit, digit, digit, digit, digit, digit}; }

enum class Effect : uint8_t { NONE, SHIFT_LEFT, SHIFT_RIGHT, FLIP_ALL, FLIP_SEQUENCE };

constexpr uint32_t SHIFT_STEP_MS = 100;
constexpr uint32_t FLIP_ALL_STEP_MS = 50;
constexpr uint32_t FLIP_SEQUENCE_STEP_MS = 10;

/// The picture `elapsed` ms after the effect started. Returns true when it is over (the picture is `to` then).
/// The flips run through 0-9: on every tube, or without `every_tube` only where the digit changes.
inline bool effect_frame(Effect effect, bool every_tube, const Digits &from, const Digits &to, uint32_t elapsed,
                         Digits &out) {
  switch (effect) {
    case Effect::SHIFT_LEFT:
    case Effect::SHIFT_RIGHT: {
      // the old and the new digits pass by with a gap of one dark tube, the first step comes at once
      const uint32_t moved = elapsed / SHIFT_STEP_MS + 1;
      if (moved > TUBE_COUNT)
        break;
      for (uint32_t i = 0; i < TUBE_COUNT; i++) {
        const bool left = effect == Effect::SHIFT_LEFT;
        // the position in: old digits, gap, new digits (counted from the side they leave to)
        const uint32_t position = (left ? i : TUBE_COUNT - 1 - i) + moved;
        if (position == TUBE_COUNT) {
          out[i] = BLANK;
          continue;
        }
        const bool old = position < TUBE_COUNT;
        const uint32_t index = old ? position : position - TUBE_COUNT - 1;
        out[i] = (old ? from : to)[left ? index : TUBE_COUNT - 1 - index];
      }
      return false;
    }
    case Effect::FLIP_ALL: {
      const uint32_t digit = elapsed / FLIP_ALL_STEP_MS;
      if (digit > 9)
        break;
      for (uint8_t i = 0; i < TUBE_COUNT; i++)
        out[i] = every_tube || from[i] != to[i] ? digit : to[i];
      return false;
    }
    case Effect::FLIP_SEQUENCE: {
      const uint32_t step = elapsed / FLIP_SEQUENCE_STEP_MS;
      uint32_t position = 0;  // of the tube among those that flip
      for (uint8_t i = 0; i < TUBE_COUNT; i++) {
        if (!every_tube && from[i] == to[i]) {
          out[i] = to[i];
          continue;
        }
        out[i] = step / 10 > position ? to[i] : step / 10 == position ? step % 10 : from[i];
        position++;
      }
      if (step / 10 >= position)
        break;
      return false;
    }
    case Effect::NONE:
      break;
  }
  out = to;
  return true;
}

/// Goes from one picture to the next with an effect.
class Animation {
 public:
  /// Does nothing if this is already the target. A running effect jumps to its end.
  void show(const Digits &target, Effect effect, bool every_tube, uint32_t now) {
    if (target == this->to_)
      return;
    this->from_ = this->to_;
    this->to_ = target;
    this->effect_ = effect;
    this->every_tube_ = every_tube;
    this->start_ = now;
  }
  Digits update(uint32_t now) {
    Digits out;
    if (effect_frame(this->effect_, this->every_tube_, this->from_, this->to_, now - this->start_, out))
      this->effect_ = Effect::NONE;
    return out;
  }
  bool is_running() const { return this->effect_ != Effect::NONE; }

 protected:
  Digits from_{all_tubes(BLANK)};
  Digits to_{all_tubes(BLANK)};
  Effect effect_{Effect::NONE};
  bool every_tube_{false};
  uint32_t start_{0};
};

constexpr uint32_t WAKE_MS = 1500;

/// Waking up: the tubes start one after the other from the left, roll through the digits and settle in the same order.
/// Falling asleep is the same backwards.
inline Digits wake_frame(const Digits &digits, uint32_t elapsed) {
  Digits out;
  for (uint32_t i = 0; i < TUBE_COUNT; i++) {
    const uint32_t start = i * 100, settled = WAKE_MS - (TUBE_COUNT - 1 - i) * 150;
    if (elapsed >= settled || digits[i] > 9) {
      out[i] = digits[i];
    } else {
      out[i] = elapsed < start ? BLANK : (elapsed / 50 + i * 3) % 10;
    }
  }
  return out;
}

/// When the effect for the whole display runs: the option of "Show every" (30 s, 1, 2, 5, 10, 20, 30 min)
constexpr bool display_effect_due(uint8_t option, uint8_t minute, uint8_t second) {
  constexpr uint8_t MINUTES[] = {0, 1, 2, 5, 10, 20, 30};
  if (option == 0)
    return second % 30 == 0;
  return option < sizeof(MINUTES) && second == 30 && minute % MINUTES[option] == 0;
}

/// The cathode protection: burns deposits off rarely used digits with full brightness, for a limited time.
class Protection {
 public:
  /// A tube or digit out of range means all of them.
  void start(uint8_t tube, uint8_t digit, uint32_t duration_ms, uint32_t now) {
    this->tube_ = tube < TUBE_COUNT ? tube : TUBE_COUNT;
    this->digit_ = digit;
    this->duration_ = duration_ms;
    this->start_ = now;
    this->active_ = true;
  }
  void stop() { this->active_ = false; }
  /// Also ends it when the time is over.
  bool update(uint32_t now) {
    if (this->active_ && now - this->start_ >= this->duration_)
      this->active_ = false;
    return this->active_;
  }
  bool is_active() const { return this->active_; }
  /// The only lit tube, or TUBE_COUNT for all of them
  uint8_t tube() const { return this->tube_; }
  /// The fixed digit, or all digits for 1 s each
  uint8_t digit(uint32_t now) const { return this->digit_ <= 9 ? this->digit_ : (now - this->start_) / 1000 % 10; }

 protected:
  bool active_{false};
  uint8_t tube_{TUBE_COUNT};
  uint8_t digit_{BLANK};
  uint32_t duration_{0};
  uint32_t start_{0};
};

}  // namespace esphome::nixie_tubes
