#pragma once

#include <array>
#include <cstdint>

#include "tube_frame.h"

// What the tubes show over time, with the timings of the original firmware. No hardware access, so that it can be
// tested on the PC. Addresses of the original functions: docs/original-firmware.md.
namespace esphome::nixie_tubes {

constexpr Digits all_tubes(uint8_t digit) { return {digit, digit, digit, digit, digit, digit}; }

/// A number on the right, with at least `min_digits` digits
constexpr Digits number_digits(uint32_t value, uint8_t min_digits) {
  Digits out = all_tubes(BLANK);
  for (uint8_t i = 0; i < TUBE_COUNT && (i < min_digits || value > 0); i++) {
    out[TUBE_COUNT - 1 - i] = value % 10;
    value /= 10;
  }
  return out;
}

enum class Effect : uint8_t { NONE, SHIFT_LEFT, SHIFT_RIGHT, FLIP_ALL, FLIP_SEQUENCE };

constexpr uint32_t SHIFT_STEP_MS = 100;
constexpr uint32_t FLIP_ALL_STEP_MS = 50;
constexpr uint32_t FLIP_SEQUENCE_STEP_MS = 10;

/// How long an effect takes on all tubes
constexpr uint32_t effect_duration(Effect effect) {
  switch (effect) {
    case Effect::SHIFT_LEFT:
    case Effect::SHIFT_RIGHT:
      return TUBE_COUNT * SHIFT_STEP_MS;
    case Effect::FLIP_ALL:
      return 10 * FLIP_ALL_STEP_MS;
    case Effect::FLIP_SEQUENCE:
      return TUBE_COUNT * 10 * FLIP_SEQUENCE_STEP_MS;
    default:
      return 0;
  }
}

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

/// How the tubes wake up. Falling asleep is the same backwards. The brightness can fade in addition to it.
enum class SwitchAnimation : uint8_t {
  NONE,        // the digits stay
  ROLL,        // the tubes start from the left, roll through the digits and settle in the same order
  ONE_BY_ONE,  // the tubes appear from the left
  CENTER,      // the tubes appear in pairs from the center
  COUNT,       // every tube counts from 0 to its digit
  SLIDE,       // the digits come in from the right
};

/// For NONE it is the length of the fade.
constexpr uint32_t switch_duration(SwitchAnimation animation) {
  switch (animation) {
    case SwitchAnimation::ROLL:
      return 1500;
    case SwitchAnimation::ONE_BY_ONE:
      return TUBE_COUNT * 150;
    case SwitchAnimation::CENTER:
      return TUBE_COUNT / 2 * 300;
    case SwitchAnimation::SLIDE:
      return TUBE_COUNT * 150;
    default:
      return 1000;
  }
}

/// The picture `elapsed` ms after the tubes started to wake up. From switch_duration() on it is `digits`.
inline Digits switch_frame(SwitchAnimation animation, const Digits &digits, uint32_t elapsed) {
  if (elapsed >= switch_duration(animation))
    return digits;
  Digits out = digits;
  for (uint32_t i = 0; i < TUBE_COUNT; i++) {
    // nothing to animate on a dark tube
    if (digits[i] > 9)
      continue;
    switch (animation) {
      case SwitchAnimation::ROLL:
        if (elapsed < i * 100) {
          out[i] = BLANK;
        } else if (elapsed < 750 + i * 150) {
          out[i] = (elapsed / 50 + i * 3) % 10;
        }
        break;
      case SwitchAnimation::ONE_BY_ONE:
        if (elapsed < (i + 1) * 150)
          out[i] = BLANK;
        break;
      case SwitchAnimation::CENTER: {
        const uint32_t distance = i < TUBE_COUNT / 2 ? TUBE_COUNT / 2 - 1 - i : i - TUBE_COUNT / 2;
        if (elapsed < (distance + 1) * 300)
          out[i] = BLANK;
        break;
      }
      case SwitchAnimation::COUNT:
        if (elapsed / 100 < digits[i])
          out[i] = elapsed / 100;
        break;
      case SwitchAnimation::SLIDE: {
        const uint32_t missing = TUBE_COUNT - elapsed / 150;
        out[i] = i < missing ? BLANK : digits[i - missing];
        break;
      }
      default:
        break;
    }
  }
  return out;
}

/// When the whole display changes, for the effect and the values of the sensor: the option of "Show every" (30 s, 1, 2, 5, 10, 20, 30 min)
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
