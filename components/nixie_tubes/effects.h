#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

#include "tube_frame.h"

// What the tubes show over time, with the timings of the original firmware, except for the fades. No hardware access, so that it can be
// tested on the PC. Addresses of the original functions: docs/hardware/in-16x6-v1.0/original-firmware.md.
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

enum class Effect : uint8_t {
  NONE,
  SHIFT_LEFT,
  SHIFT_RIGHT,
  FLIP_ALL,
  FLIP_SEQUENCE,
  // At the end, so that the selected option survives an update.
  FADE,       // the old digit fades out, then the new one fades in
  CROSSFADE,  // the old digit blends into the new one
  GLOW,       // the new digit is there at once, brighter than the others, and settles
  CATHODE_ORDER,  // the digit moves through the depth of the tube, see CATHODE_STACK
  ODOMETER,       // a digit that carries spins once through all digits, the others blend like in CROSSFADE
  DECODE,         // every tube shows random digits, and they lock in one after the other in a random order
  RUBBER_BAND,    // the digits leave to the right and come back from the left, one after the other
  FLIP_STAGGERED,  // like FLIP_SEQUENCE, but the next digit starts before the last one is done
};

constexpr uint32_t SHIFT_STEP_MS = 100;
constexpr uint32_t FLIP_ALL_STEP_MS = 50;
constexpr uint32_t FLIP_SEQUENCE_STEP_MS = 10;
/// Slower than in sequence, so that two or three digits flip at once, and six take as long
constexpr uint32_t FLIP_STAGGERED_STEP_MS = 20;
constexpr uint32_t FLIP_STAGGERED_DELAY_MS = 80;
constexpr uint32_t FADE_MS = 400;
constexpr uint32_t GLOW_MS = 400;
constexpr uint32_t CATHODE_STEP_MS = 50;
constexpr uint32_t ODOMETER_STEP_MS = 40;
constexpr uint32_t ODOMETER_SPIN_MS = 10 * ODOMETER_STEP_MS;
constexpr uint32_t DECODE_STEP_MS = 50;
/// When the first tube locks in, and from one to the next
constexpr uint32_t DECODE_FIRST_LOCK_MS = 300;
constexpr uint32_t DECODE_LOCK_STEP_MS = 120;
constexpr uint32_t RUBBER_STEP_MS = 40;
/// In RUBBER_BAND: the first digit comes in with this step, after one in which all tubes are dark, and the last one ten steps later
constexpr uint32_t RUBBER_IN_STEP = 2 * TUBE_COUNT;
/// How bright a digit looks while it flips, compared to the others
constexpr float FLIP_LEVEL = 0.7f;

/// A number that looks random, but is always the same for the same value
constexpr uint32_t scramble(uint32_t value) {
  value = (value + 1) * 2654435761U;
  value = (value ^ value >> 15) * 0x85EBCA6BU;
  return value ^ value >> 13;
}
/// Makes the tubes and dots different from each other in FLICKER. `seed` is the one of the whole animation, `light` is a
/// tube, or TUBE_COUNT + a dot.
constexpr uint32_t light_seed(uint32_t seed, uint32_t light) { return scramble(seed ^ (light + 1) * 0x9E3779B9U); }

/// The digits of an IN-16 from the front to the back. Likely, not proven. The sources: docs/development/effects.md
constexpr std::array<uint8_t, 10> CATHODE_STACK{6, 5, 2, 4, 8, 0, 3, 7, 9, 1};
/// From 0 (front) to 9 (back). A dark tube is behind them.
constexpr uint32_t cathode_depth(uint8_t digit) {
  return std::find(CATHODE_STACK.begin(), CATHODE_STACK.end(), digit) - CATHODE_STACK.begin();
}
constexpr uint32_t cathode_distance(uint8_t from, uint8_t to) {
  const uint32_t a = cathode_depth(from), b = cathode_depth(to);
  return a > b ? a - b : b - a;
}

/// Whether a digit spins in ODOMETER. In both directions: a countdown would spin every second otherwise.
constexpr bool odometer_spins(uint8_t from, uint8_t to) {
  return from <= 9 && to <= 9 && (from > to ? from - to : to - from) > 1;
}

/// The place of a tube or dot in a random order of the first `count` ones. Their seeds are never the same, so there are never two
/// at the same place.
constexpr uint32_t light_rank(uint32_t seed, uint32_t light, uint32_t count) {
  uint32_t rank = 0;
  for (uint32_t other = 0; other < count; other++)
    rank += light_seed(seed, other) < light_seed(seed, light);
  return rank;
}

/// When a tube of DECODE shows its digit
constexpr uint32_t decode_lock(uint32_t seed, uint32_t tube) {
  return DECODE_FIRST_LOCK_MS + light_rank(seed, tube, TUBE_COUNT) * DECODE_LOCK_STEP_MS;
}
/// And what it shows before
constexpr uint8_t decode_digit(uint32_t seed, uint32_t tube, uint32_t elapsed) {
  const uint32_t step = elapsed / DECODE_STEP_MS;
  // even and odd digits take turns, so it is never the same one twice in a row
  return light_seed(seed + step, tube) % 5 * 2 + (step + tube) % 2;
}

/// The flips from one tube to the next: how long each digit is lit, and when the next tube starts
struct FlipTiming {
  uint32_t step_ms, delay_ms;
  constexpr uint32_t get_tube_duration() const { return 10 * this->step_ms; }
  constexpr uint32_t get_duration(uint32_t tubes) const { return tubes == 0 ? 0 : (tubes - 1) * this->delay_ms + this->get_tube_duration(); }
  /// The digit of the tube at `position` among those that flip: 0 to 9, below 0 before its flip, and above 9 after it
  constexpr int get_digit(uint32_t position, uint32_t elapsed) const {
    const uint32_t start = position * this->delay_ms;
    return elapsed < start ? -1 : static_cast<int>(std::min<uint32_t>((elapsed - start) / this->step_ms, 10));
  }
};
constexpr FlipTiming IN_SEQUENCE{FLIP_SEQUENCE_STEP_MS, 10 * FLIP_SEQUENCE_STEP_MS};
constexpr FlipTiming STAGGERED{FLIP_STAGGERED_STEP_MS, FLIP_STAGGERED_DELAY_MS};

/// How long an effect takes on all tubes. CATHODE_ORDER and ODOMETER: at most, see changed_digits_duration().
constexpr uint32_t effect_duration(Effect effect) {
  switch (effect) {
    case Effect::SHIFT_LEFT:
    case Effect::SHIFT_RIGHT:
      return TUBE_COUNT * SHIFT_STEP_MS;
    case Effect::FLIP_ALL:
      return 10 * FLIP_ALL_STEP_MS;
    case Effect::FLIP_SEQUENCE:
      return IN_SEQUENCE.get_duration(TUBE_COUNT);
    case Effect::FLIP_STAGGERED:
      return STAGGERED.get_duration(TUBE_COUNT);
    case Effect::FADE:
    case Effect::CROSSFADE:
      return FADE_MS;
    case Effect::GLOW:
      return GLOW_MS;
    case Effect::CATHODE_ORDER:
      return (CATHODE_STACK.size() - 1) * CATHODE_STEP_MS;
    case Effect::ODOMETER:
      return ODOMETER_SPIN_MS + (TUBE_COUNT - 1) * ODOMETER_STEP_MS;
    case Effect::DECODE:
      return DECODE_FIRST_LOCK_MS + (TUBE_COUNT - 1) * DECODE_LOCK_STEP_MS;
    case Effect::RUBBER_BAND:
      return (RUBBER_IN_STEP + 2 * (TUBE_COUNT - 1) - 1) * RUBBER_STEP_MS;
    default:
      return 0;
  }
}

/// How long the new digit takes to come in, if a single one changes like in most seconds. 0 if it is there at once.
constexpr uint32_t new_digit_duration(Effect effect) {
  switch (effect) {
    case Effect::FLIP_SEQUENCE:
      return IN_SEQUENCE.get_tube_duration();
    case Effect::FLIP_STAGGERED:
      return STAGGERED.get_tube_duration();
    case Effect::CATHODE_ORDER:
      // about the average of the seconds: it depends on the digits, from 0 to 300 ms
      return 3 * CATHODE_STEP_MS;
    case Effect::FLIP_ALL:
      return effect_duration(effect);
    case Effect::FADE:
    case Effect::CROSSFADE:
    case Effect::ODOMETER:
      // in the first half the old digit is still the brighter one
      return FADE_MS / 2;
    default:
      return 0;
  }
}

/// How long an effect takes if it only plays on the digits that change
constexpr uint32_t changed_digits_duration(Effect effect, const Digits &from, const Digits &to) {
  uint32_t changed = 0;
  for (uint8_t i = 0; i < TUBE_COUNT; i++)
    changed += from[i] != to[i];
  if (effect == Effect::FLIP_SEQUENCE)
    return IN_SEQUENCE.get_duration(changed);
  if (effect == Effect::FLIP_STAGGERED)
    return STAGGERED.get_duration(changed);
  if (changed == 0)
    return 0;
  if (effect == Effect::CATHODE_ORDER) {
    uint32_t distance = 0;
    for (uint8_t i = 0; i < TUBE_COUNT; i++)
      distance = std::max(distance, cathode_distance(from[i], to[i]));
    // only the cathodes between the two digits: neighbours just switch
    return (distance - 1) * CATHODE_STEP_MS;
  }
  if (effect == Effect::ODOMETER) {
    uint32_t spins = 0;
    for (uint8_t i = 0; i < TUBE_COUNT; i++)
      spins += odometer_spins(from[i], to[i]);
    // without one it is a crossfade
    return spins == 0 ? FADE_MS : ODOMETER_SPIN_MS + (spins - 1) * ODOMETER_STEP_MS;
  }
  return effect_duration(effect);
}

/// The picture `elapsed` ms after the effect started. Returns true when it is over (the picture is `to` then).
/// The flips run through 0-9: on every tube, or without `every_tube` only where the digit changes. `seed` makes DECODE different
/// every time.
inline bool effect_frame(Effect effect, bool every_tube, const Digits &from, const Digits &to, uint32_t elapsed,
                         Digits &out, uint32_t seed = 0) {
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
    case Effect::FLIP_SEQUENCE:
    case Effect::FLIP_STAGGERED: {
      const FlipTiming &timing = effect == Effect::FLIP_SEQUENCE ? IN_SEQUENCE : STAGGERED;
      uint32_t position = 0;  // of the tube among those that flip
      for (uint8_t i = 0; i < TUBE_COUNT; i++) {
        if (!every_tube && from[i] == to[i]) {
          out[i] = to[i];
          continue;
        }
        const int digit = timing.get_digit(position, elapsed);
        out[i] = digit > 9 ? to[i] : digit < 0 ? from[i] : digit;
        position++;
      }
      if (elapsed >= timing.get_duration(position))
        break;
      return false;
    }
    case Effect::FADE:
    case Effect::CROSSFADE:
      // the brightness comes from effect_fading()
      if (elapsed >= FADE_MS)
        break;
      out = effect == Effect::FADE && elapsed < FADE_MS / 2 ? from : to;
      return false;
    case Effect::GLOW:
      if (elapsed >= GLOW_MS)
        break;
      out = to;
      return false;
    case Effect::CATHODE_ORDER: {
      const uint32_t duration = changed_digits_duration(effect, from, to);
      if (elapsed >= duration)
        break;
      // counted back from the end, so that all tubes get there together
      const uint32_t left = (duration - elapsed + CATHODE_STEP_MS - 1) / CATHODE_STEP_MS;
      for (uint8_t i = 0; i < TUBE_COUNT; i++) {
        const uint32_t depth = cathode_depth(to[i]);
        out[i] = left >= cathode_distance(from[i], to[i]) ? from[i] : CATHODE_STACK[cathode_depth(from[i]) > depth ? depth + left : depth - left];
      }
      return false;
    }
    case Effect::ODOMETER: {
      // the digits that don't spin blend, see effect_fading()
      if (elapsed >= changed_digits_duration(effect, from, to))
        break;
      out = to;
      uint32_t start = 0;
      for (uint32_t i = TUBE_COUNT; i-- > 0;) {
        if (!odometer_spins(from[i], to[i]))
          continue;
        const uint32_t step = elapsed < start ? 0 : (elapsed - start) / ODOMETER_STEP_MS;
        if (elapsed < start) {
          out[i] = from[i];
        } else if (step < 10) {
          // like the reel: up over the 9 to a lower digit, down over the 0 to a higher one
          out[i] = (to[i] + (from[i] > to[i] ? step : 10 - step)) % 10;
        }
        start += ODOMETER_STEP_MS;
      }
      return false;
    }
    case Effect::DECODE:
      if (elapsed >= effect_duration(effect))
        break;
      for (uint8_t i = 0; i < TUBE_COUNT; i++) {
        const bool dark = from[i] == BLANK && to[i] == BLANK;
        out[i] = dark || elapsed >= decode_lock(seed, i) ? to[i] : decode_digit(seed, i, elapsed);
      }
      return false;
    case Effect::RUBBER_BAND: {
      if (elapsed >= effect_duration(effect))
        break;
      // the first step comes at once
      const uint32_t step = elapsed / RUBBER_STEP_MS + 1;
      out = all_tubes(BLANK);
      for (uint32_t i = 0; i < TUBE_COUNT; i++) {
        // the right one goes first, both out and in
        const uint32_t before = TUBE_COUNT - 1 - i;
        const uint32_t position = step > before ? i + step - before : i;
        if (position < TUBE_COUNT)
          out[position] = from[i];
        const uint32_t start = RUBBER_IN_STEP + 2 * before;
        if (step >= start)
          out[std::min(i, step - start)] = to[i];
      }
      return false;
    }
    case Effect::NONE:
      break;
  }
  out = to;
  return true;
}

/// The brightness of the digits during an effect. Without one, all of them have their normal one.
struct Fading {
  /// How bright each tube looks, from 0 to 1
  std::array<float, TUBE_COUNT> levels{1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
  /// The part of the light that the new digit gets. The old digit gets the rest, so the tube is not darker.
  std::array<float, TUBE_COUNT> shares{1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
  Digits old_digits{all_tubes(BLANK)};
  /// How much brighter than normal each tube is, from 1 to 0
  std::array<float, TUBE_COUNT> glow{};
};

/// From 1 to 0
constexpr float glow_level(uint32_t elapsed) {
  const float left = 1.0f - static_cast<float>(elapsed) / GLOW_MS;
  return left * left;
}
/// Only the tubes that change take part
inline Fading effect_fading(Effect effect, const Digits &from, const Digits &to, uint32_t elapsed) {
  Fading out;
  const uint32_t duration = effect == Effect::ODOMETER ? changed_digits_duration(effect, from, to) : effect_duration(effect);
  if (elapsed >= duration)
    return out;
  const float progress = static_cast<float>(elapsed) / duration;
  uint32_t position = 0;  // of the tube among those that flip
  for (uint8_t i = 0; i < TUBE_COUNT; i++) {
    if (from[i] == to[i])
      continue;
    switch (effect) {
      case Effect::FLIP_ALL:
        out.levels[i] = FLIP_LEVEL;
        break;
      case Effect::FLIP_SEQUENCE:
      case Effect::FLIP_STAGGERED: {
        const int digit = (effect == Effect::FLIP_SEQUENCE ? IN_SEQUENCE : STAGGERED).get_digit(position, elapsed);
        if (digit >= 0 && digit <= 9)
          out.levels[i] = FLIP_LEVEL;
        position++;
        break;
      }
      case Effect::FADE:
        out.levels[i] = progress < 0.5f ? 1.0f - 2.0f * progress : 2.0f * progress - 1.0f;
        break;
      case Effect::CROSSFADE:
        out.shares[i] = progress;
        out.old_digits[i] = from[i];
        break;
      case Effect::ODOMETER:
        // ends together with the last one that spins
        if (!odometer_spins(from[i], to[i])) {
          const uint32_t start = duration - FADE_MS;
          out.shares[i] = elapsed < start ? 0.0f : static_cast<float>(elapsed - start) / FADE_MS;
          out.old_digits[i] = from[i];
        }
        break;
      case Effect::GLOW:
        // a digit that disappears has nothing to glow
        if (to[i] <= 9)
          out.glow[i] = glow_level(elapsed);
        break;
      default:
        break;
    }
  }
  return out;
}

/// What is on the tubes, with the brightness of the digits
struct TubePicture {
  Digits digits{all_tubes(BLANK)};
  Fading fading;
  /// The brighter one of two digits that blend
  uint8_t get_main_digit(uint8_t tube) const { return this->fading.shares[tube] < 0.5f ? this->fading.old_digits[tube] : this->digits[tube]; }
  /// Another digit, without a digit effect
  void set_tube(uint8_t tube, uint8_t digit) {
    this->digits[tube] = digit;
    this->fading.levels[tube] = this->fading.shares[tube] = 1.0f;
    this->fading.old_digits[tube] = BLANK;
    this->fading.glow[tube] = 0.0f;
  }
};

/// The effects of the whole display get these instead of digits: which tube of which picture is there, the old or the new one
constexpr uint8_t FIRST_OLD_TUBE = 16;
constexpr uint8_t FIRST_NEW_TUBE = FIRST_OLD_TUBE + TUBE_COUNT;
constexpr Digits tubes_from(uint8_t first) {
  return {first, static_cast<uint8_t>(first + 1), static_cast<uint8_t>(first + 2), static_cast<uint8_t>(first + 3),
          static_cast<uint8_t>(first + 4), static_cast<uint8_t>(first + 5)};
}
constexpr Digits OLD_TUBES = tubes_from(FIRST_OLD_TUBE);
constexpr Digits NEW_TUBES = tubes_from(FIRST_NEW_TUBE);

/// The frame of an effect of the whole display, with OLD_TUBES, NEW_TUBES, digits of the effect and BLANK. Returns true when it is over.
/// CATHODE_ORDER and ODOMETER depend on the digits, so they can't play on the whole display.
inline bool transition_frame(Effect effect, uint32_t elapsed, uint32_t seed, Digits &out) {
  if (effect == Effect::CATHODE_ORDER || effect == Effect::ODOMETER)
    effect = Effect::NONE;
  return effect_frame(effect, true, OLD_TUBES, NEW_TUBES, elapsed, out, seed);
}

/// Goes from the old picture to the new one. Both can change meanwhile with their own effects: each tube shows the old one until the
/// effect gets there, and the new one after it. Returns true when it is over (the picture is the new one then).
inline bool transition_picture(Effect effect, uint32_t elapsed, uint32_t seed, const TubePicture &old_picture,
                               const TubePicture &new_picture, TubePicture &out) {
  out = new_picture;
  Digits frame;
  if (transition_frame(effect, elapsed, seed, frame))
    return true;
  const Fading fading = effect_fading(effect, OLD_TUBES, NEW_TUBES, elapsed);
  for (uint8_t i = 0; i < TUBE_COUNT; i++) {
    if (effect == Effect::CROSSFADE) {
      // a tube can only blend two digits, so the darker ones of their own effects are left out
      const uint8_t old_digit = old_picture.get_main_digit(i), new_digit = new_picture.get_main_digit(i);
      if (old_digit == new_digit)
        continue;
      const float share = fading.shares[i];
      out.digits[i] = new_digit;
      out.fading.old_digits[i] = old_digit;
      out.fading.shares[i] = share;
      out.fading.levels[i] = old_picture.fading.levels[i] * (1.0f - share) + new_picture.fading.levels[i] * share;
      out.fading.glow[i] = old_picture.fading.glow[i] * (1.0f - share) + new_picture.fading.glow[i] * share;
      continue;
    }
    // DECODE leaves tubes alone that are dark in both
    if (effect == Effect::DECODE && old_picture.digits[i] == BLANK && new_picture.digits[i] == BLANK)
      continue;
    if (frame[i] < FIRST_OLD_TUBE) {
      out.set_tube(i, frame[i]);
      out.fading.levels[i] = fading.levels[i];
      continue;
    }
    const bool is_old = frame[i] < FIRST_NEW_TUBE;
    const TubePicture &picture = is_old ? old_picture : new_picture;
    const uint8_t tube = frame[i] - (is_old ? FIRST_OLD_TUBE : FIRST_NEW_TUBE);
    out.digits[i] = picture.digits[tube];
    out.fading.levels[i] = fading.levels[i] * picture.fading.levels[tube];
    out.fading.shares[i] = picture.fading.shares[tube];
    out.fading.old_digits[i] = picture.fading.old_digits[tube];
    out.fading.glow[i] = picture.fading.glow[tube];
    if (effect == Effect::GLOW && out.digits[i] <= 9)
      out.fading.glow[i] = std::max(out.fading.glow[i], glow_level(elapsed));
  }
  return false;
}

/// What a dot shows during an effect of the whole display: how much of the light of `dot` in the old and in the new picture
struct DotTransition {
  uint8_t dot;
  float old_level, new_level;
};
/// Dot 0 is between tubes 1 and 2, dot 1 between tubes 3 and 4 (from 0). It belongs to them: it moves with the digits, or changes when the
/// effect has passed both.
inline DotTransition transition_dot(Effect effect, uint32_t elapsed, uint32_t seed, uint8_t dot) {
  Digits frame;
  if (transition_frame(effect, elapsed, seed, frame))
    return {dot, 0.0f, 1.0f};
  const uint8_t left = frame[2 * dot + 1], right = frame[2 * dot + 2];
  if (effect == Effect::SHIFT_LEFT || effect == Effect::SHIFT_RIGHT || effect == Effect::RUBBER_BAND) {
    for (const uint8_t other : {0, 1}) {
      const uint8_t tube = 2 * other + 1;
      for (const uint8_t first : {FIRST_OLD_TUBE, FIRST_NEW_TUBE}) {
        if (left == first + tube && right == first + tube + 1)
          return {other, first == FIRST_OLD_TUBE ? 1.0f : 0.0f, first == FIRST_NEW_TUBE ? 1.0f : 0.0f};
      }
    }
    return {dot, 0.0f, 0.0f};
  }
  const Fading fading = effect_fading(effect, OLD_TUBES, NEW_TUBES, elapsed);
  if (effect == Effect::CROSSFADE)
    return {dot, 1.0f - fading.shares[0], fading.shares[0]};
  const float level = effect == Effect::FADE ? fading.levels[0] : 1.0f;
  const bool is_new = left >= FIRST_NEW_TUBE && right >= FIRST_NEW_TUBE;
  return {dot, is_new ? 0.0f : level, is_new ? level : 0.0f};
}

/// How fast effects and animations run, in percent of the normal speed. The functions for the pictures always get the normal time.
class Speed {
 public:
  void set_percent(uint16_t percent) { this->percent_ = std::max<uint16_t>(percent, 1); }
  /// From the real time to the normal one
  uint32_t to_normal(uint32_t real_ms) const {
    return std::min<uint64_t>(static_cast<uint64_t>(real_ms) * this->percent_ / 100, UINT32_MAX);
  }
  /// How long something really takes
  uint32_t to_real(uint32_t normal_ms) const { return normal_ms * 100 / this->percent_; }

 protected:
  uint16_t percent_{100};
};

/// Goes from one picture to the next with an effect on the digits that change.
class Animation {
 public:
  /// Does nothing if this is already the target. A running effect jumps to its end.
  void show(const Digits &target, Effect effect, uint32_t now) {
    if (target == this->to_)
      return;
    this->from_ = this->to_;
    this->to_ = target;
    this->effect_ = effect;
    this->start_ = now;
  }
  Digits update(uint32_t now) {
    Digits out;
    if (effect_frame(this->effect_, false, this->from_, this->to_, this->speed_.to_normal(now - this->start_), out,
                     scramble(this->start_)))
      this->effect_ = Effect::NONE;
    return out;
  }
  /// The brightness of the digits of update()
  Fading get_fading(uint32_t now) const {
    return effect_fading(this->effect_, this->from_, this->to_, this->speed_.to_normal(now - this->start_));
  }
  void set_speed(uint16_t percent) { this->speed_.set_percent(percent); }
  /// How long an effect that started at `start` has been running, at normal speed
  uint32_t get_position(uint32_t start, uint32_t now) const { return this->speed_.to_normal(now - start); }
  /// How long an effect takes on all tubes at this speed
  uint32_t get_duration(Effect effect) const { return this->speed_.to_real(effect_duration(effect)); }
  /// How long a single new digit takes to come in at this speed
  uint32_t get_new_digit_duration(Effect effect) const { return this->speed_.to_real(new_digit_duration(effect)); }
  /// How long an effect takes from the current picture to the target, only on the digits that change
  uint32_t get_duration_to(const Digits &target, Effect effect) const {
    return this->speed_.to_real(changed_digits_duration(effect, this->to_, target));
  }
  const Digits &get_target() const { return this->to_; }
  bool is_running() const { return this->effect_ != Effect::NONE; }
  /// Jumps to the end of the running effect
  void finish() { this->effect_ = Effect::NONE; }

 protected:
  Digits from_{all_tubes(BLANK)};
  Digits to_{all_tubes(BLANK)};
  Speed speed_;
  Effect effect_{Effect::NONE};
  uint32_t start_{0};
};

/// How the tubes wake up. Falling asleep is the same backwards. The brightness can fade in addition to it, the one of the
/// whole display and the one of each digit and dot when it appears.
enum class SwitchAnimation : uint8_t {
  NONE,        // the digits stay
  ROLL,        // the tubes start from the left, roll through the digits and settle in the same order
  ONE_BY_ONE,  // the tubes and dots appear from the left
  CENTER,      // the tubes and dots appear in pairs from the center
  COUNT,       // every tube counts from 0 to its digit
  SLIDE,       // the digits come in from the right
  // The same flip as Effect::FLIP_SEQUENCE. At the end, so that the selected option survives an update.
  FLIP_SEQUENCE,    // all tubes are lit, and one after the other flips from the left
  ONE_BY_ONE_FLIP,  // like ONE_BY_ONE, each tube flips when it appears
  CENTER_FLIP,      // like CENTER, each pair of tubes flips when it appears
  FLICKER,          // the tubes and dots ignite one after the other in no order, and flicker until they are stable
  SLOT_MACHINE,     // all tubes roll fast, slow down and stop at their digit, one after the other from the left
  DECODE,           // like Effect::DECODE
  CATHODE_ORDER,    // every tube goes through the digits from the back of the tube to its own, see CATHODE_STACK
  GLINTS,           // the tubes and dots flash one after the other in no order, sink to a dim glow, and get bright together
  FLIP_STAGGERED,   // like Effect::FLIP_STAGGERED, all tubes are lit before
};

/// One dot between tubes 2 and 3, and one between tubes 4 and 5
constexpr uint8_t DOT_COUNT = 2;
/// How long CATHODE_ORDER shows each digit while the tubes wake up
constexpr uint32_t CATHODE_WAKE_STEP_MS = 100;
/// How long one tube flips through 0-9
constexpr uint32_t FLIP_TUBE_MS = 10 * FLIP_SEQUENCE_STEP_MS;
constexpr uint32_t FLICKER_STEP_MS = 35;
/// When the last tube starts to flicker
constexpr uint32_t FLICKER_DELAY_MS = 300;
/// A flickering tube is stable after this time at the earliest, and after appear_duration() at the latest
constexpr uint32_t FLICKER_MIN_MS = 400;

/// A glint, here and as an ambient effect: from one to the next, how long each one takes, and how much of it to its peak
constexpr uint32_t GLINT_STEP_MS = 120;
constexpr uint32_t GLINT_TUBE_MS = 680;
constexpr uint32_t GLINT_RISE_MS = 80;
/// The dim glow after the glint of a tube, and when all of them start to get bright. The last glint ends meanwhile.
constexpr float GLINTS_GLOW = 0.35f;
constexpr uint32_t GLINTS_BRIGHTEN_MS = 1400;

/// How long a tube of SLOT_MACHINE shows each digit while it rolls fast
constexpr uint32_t REEL_STEP_MS = 30;
/// And how long the last ones before it stops, backwards from the last
constexpr uint32_t REEL_SLOWDOWN_MS[] = {160, 130, 100, 75, 55, 40};
/// When the first tube stops
constexpr uint32_t REEL_FIRST_STOP_MS = 650;
/// From one stop to the next. As long as the last step: when a tube stops, the next one moves to its last digit but one.
constexpr uint32_t REEL_STOP_STEP_MS = REEL_SLOWDOWN_MS[0];

/// How many digits a tube of SLOT_MACHINE is away from its own, `left` ms before it stops
constexpr uint32_t reel_steps_left(uint32_t left) {
  uint32_t steps = 0;
  for (const uint32_t duration : REEL_SLOWDOWN_MS) {
    if (left == 0)
      return steps;
    left -= std::min(left, duration);
    steps++;
  }
  return steps + (left + REEL_STEP_MS - 1) / REEL_STEP_MS;
}

/// How long a digit or dot takes to appear. In COUNT, the flips of all tubes, SLOT_MACHINE, DECODE and CATHODE_ORDER all of them
/// appear together at the start.
constexpr uint32_t appear_duration(SwitchAnimation animation) {
  switch (animation) {
    case SwitchAnimation::ROLL:
    case SwitchAnimation::ONE_BY_ONE:
    case SwitchAnimation::SLIDE:
      return 150;
    case SwitchAnimation::CENTER:
    case SwitchAnimation::COUNT:
    case SwitchAnimation::FLIP_SEQUENCE:
    case SwitchAnimation::FLIP_STAGGERED:
    case SwitchAnimation::SLOT_MACHINE:
    case SwitchAnimation::DECODE:
    case SwitchAnimation::CATHODE_ORDER:
      return 300;
    case SwitchAnimation::ONE_BY_ONE_FLIP:
    case SwitchAnimation::CENTER_FLIP:
      return FLIP_TUBE_MS;
    case SwitchAnimation::FLICKER:
      return 700;
    case SwitchAnimation::GLINTS:
      return GLINT_TUBE_MS;
    default:
      return 0;
  }
}

/// For NONE it is the length of the fade.
constexpr uint32_t switch_duration(SwitchAnimation animation) {
  switch (animation) {
    case SwitchAnimation::ROLL:
      return 1500;
    case SwitchAnimation::ONE_BY_ONE:
    case SwitchAnimation::ONE_BY_ONE_FLIP:
      return (TUBE_COUNT + DOT_COUNT) * appear_duration(animation);
    case SwitchAnimation::CENTER:
    case SwitchAnimation::CENTER_FLIP:
      return (TUBE_COUNT + DOT_COUNT) / 2 * appear_duration(animation);
    case SwitchAnimation::SLIDE:
      return TUBE_COUNT * appear_duration(animation);
    case SwitchAnimation::FLIP_SEQUENCE:
      return appear_duration(animation) + effect_duration(Effect::FLIP_SEQUENCE);
    case SwitchAnimation::FLIP_STAGGERED:
      return appear_duration(animation) + effect_duration(Effect::FLIP_STAGGERED);
    case SwitchAnimation::FLICKER:
      return FLICKER_DELAY_MS + appear_duration(animation);
    case SwitchAnimation::SLOT_MACHINE:
      return REEL_FIRST_STOP_MS + (TUBE_COUNT - 1) * REEL_STOP_STEP_MS;
    case SwitchAnimation::DECODE:
      return effect_duration(Effect::DECODE);
    case SwitchAnimation::GLINTS:
      return 2000;
    default:
      return 1000;
  }
}

/// When a tube starts to appear, in ms after the start. Only FLICKER and GLINTS are different with another seed here.
constexpr uint32_t tube_start(SwitchAnimation animation, uint32_t tube, uint32_t seed = 0) {
  switch (animation) {
    case SwitchAnimation::ROLL:
      return tube * 100;
    case SwitchAnimation::SLIDE:
      return (TUBE_COUNT - 1 - tube) * appear_duration(animation);
    case SwitchAnimation::ONE_BY_ONE:
    case SwitchAnimation::ONE_BY_ONE_FLIP:
      // there is a dot after every second tube
      return (tube + tube / 2) * appear_duration(animation);
    case SwitchAnimation::CENTER:
    case SwitchAnimation::CENTER_FLIP: {
      const uint32_t distance = tube < TUBE_COUNT / 2 ? TUBE_COUNT / 2 - 1 - tube : tube - TUBE_COUNT / 2;
      // the dots come after the first pair
      return (distance == 0 ? 0 : distance + 1) * appear_duration(animation);
    }
    case SwitchAnimation::FLICKER:
      return light_seed(seed, tube) % (FLICKER_DELAY_MS + 1);
    case SwitchAnimation::GLINTS:
      return light_rank(seed, tube, TUBE_COUNT + DOT_COUNT) * GLINT_STEP_MS;
    default:
      return 0;
  }
}

/// The same for a dot
constexpr uint32_t dot_start(SwitchAnimation animation, uint32_t dot, uint32_t seed = 0) {
  switch (animation) {
    case SwitchAnimation::ONE_BY_ONE:
    case SwitchAnimation::ONE_BY_ONE_FLIP:
      return (2 + 3 * dot) * appear_duration(animation);
    case SwitchAnimation::CENTER:
    case SwitchAnimation::CENTER_FLIP:
      return appear_duration(animation);
    case SwitchAnimation::SLIDE:
      // with the tube on its left
      return tube_start(animation, 2 * dot + 1);
    case SwitchAnimation::FLICKER:
      return light_seed(seed, TUBE_COUNT + dot) % (FLICKER_DELAY_MS + 1);
    case SwitchAnimation::GLINTS:
      return light_rank(seed, TUBE_COUNT + dot, TUBE_COUNT + DOT_COUNT) * GLINT_STEP_MS;
    default:
      // with the tube on its right
      return tube_start(animation, 2 * dot + 2);
  }
}

/// How long a digit or dot flickers until it is stable
constexpr uint32_t flicker_duration(uint32_t seed) {
  return FLICKER_MIN_MS + scramble(seed) % (appear_duration(SwitchAnimation::FLICKER) - FLICKER_MIN_MS + 1);
}
/// The brightness of a flickering digit or dot: dark or lit, and lit more often the longer it runs. With a fade it also gets
/// brighter. It is stable after `duration`.
constexpr float flicker_level(uint32_t seed, uint32_t elapsed, uint32_t duration, bool fade) {
  if (elapsed >= duration)
    return 1.0f;
  const float progress = static_cast<float>(elapsed) / duration;
  // It starts with a flash, so that every tube flickers. The rest is the same again when the animation goes backwards.
  const uint32_t step = elapsed / FLICKER_STEP_MS;
  if (step == 1 || (step > 1 && scramble(seed + step * 40503U) % 100 >= 30 + 70 * progress))
    return 0.0f;
  return fade ? 0.4f + 0.6f * progress : 1.0f;
}

/// The light of a glint, from 0 up to 1 and slowly back to 0
constexpr float glint_light(uint32_t elapsed) {
  if (elapsed >= GLINT_TUBE_MS)
    return 0.0f;
  const float left = elapsed < GLINT_RISE_MS ? static_cast<float>(elapsed) / GLINT_RISE_MS
                                             : 1.0f - static_cast<float>(elapsed - GLINT_RISE_MS) / (GLINT_TUBE_MS - GLINT_RISE_MS);
  return left * left;
}
/// The brightness of a digit or dot in GLINTS that starts to appear at `start`, before the end of the animation. A fade only makes
/// the start of the glint softer.
constexpr float glints_level(uint32_t start, uint32_t elapsed, bool fade) {
  const uint32_t lit = elapsed - start;
  if (lit < GLINT_RISE_MS)
    return fade ? static_cast<float>(lit) / GLINT_RISE_MS : 1.0f;
  const uint32_t brightening = elapsed - std::min(elapsed, GLINTS_BRIGHTEN_MS);
  const float glow = GLINTS_GLOW + (1.0f - GLINTS_GLOW) * brightening / (switch_duration(SwitchAnimation::GLINTS) - GLINTS_BRIGHTEN_MS);
  return glow + (1.0f - glow) * glint_light(lit);
}

/// The brightness of a digit or dot that starts to appear at `start`, from 0 to 1. Without a fade it is there at once.
/// `seed` is from light_seed(), for FLICKER.
constexpr float appear_level(SwitchAnimation animation, uint32_t start, uint32_t elapsed, bool fade, uint32_t seed = 0) {
  if (elapsed < start)
    return 0.0f;
  const uint32_t duration = appear_duration(animation);
  if (animation == SwitchAnimation::GLINTS)
    return elapsed < switch_duration(animation) ? glints_level(start, elapsed, fade) : 1.0f;
  if (animation == SwitchAnimation::FLICKER && elapsed - start < duration)
    return flicker_level(seed, elapsed - start, flicker_duration(seed), fade);
  return fade && elapsed - start < duration ? static_cast<float>(elapsed - start) / duration : 1.0f;
}

/// The picture `elapsed` ms after the tubes started to wake up. From switch_duration() on it is `digits`.
inline Digits switch_frame(SwitchAnimation animation, const Digits &digits, uint32_t elapsed, uint32_t seed = 0) {
  if (elapsed >= switch_duration(animation))
    return digits;
  Digits out = digits;
  for (uint32_t i = 0; i < TUBE_COUNT; i++) {
    // nothing to animate on a dark tube
    if (digits[i] > 9)
      continue;
    const uint32_t start = tube_start(animation, i, seed);
    if (elapsed < start) {
      out[i] = BLANK;
      continue;
    }
    switch (animation) {
      case SwitchAnimation::ROLL:
        if (elapsed < 750 + i * 150)
          out[i] = (elapsed / 50 + i * 3) % 10;
        break;
      case SwitchAnimation::COUNT:
        if (elapsed / 100 < digits[i])
          out[i] = elapsed / 100;
        break;
      case SwitchAnimation::DECODE:
        if (elapsed < decode_lock(seed, i))
          out[i] = decode_digit(seed, i, elapsed);
        break;
      case SwitchAnimation::CATHODE_ORDER: {
        const uint32_t depth = CATHODE_STACK.size() - 1 - elapsed / CATHODE_WAKE_STEP_MS;
        if (depth > cathode_depth(digits[i]))
          out[i] = CATHODE_STACK[depth];
        break;
      }
      case SwitchAnimation::SLIDE:
        out[i] = digits[(elapsed - start) / appear_duration(animation)];
        break;
      case SwitchAnimation::FLIP_STAGGERED: {
        const int digit = elapsed < appear_duration(animation) ? -1 : STAGGERED.get_digit(i, elapsed - appear_duration(animation));
        if (digit >= 0 && digit <= 9)
          out[i] = digit;
        break;
      }
      case SwitchAnimation::FLIP_SEQUENCE:
      case SwitchAnimation::ONE_BY_ONE_FLIP:
      case SwitchAnimation::CENTER_FLIP: {
        // the first tube flips when all of them have appeared
        const uint32_t flip_start =
            animation == SwitchAnimation::FLIP_SEQUENCE ? appear_duration(animation) + i * FLIP_TUBE_MS : start;
        if (elapsed >= flip_start && elapsed - flip_start < FLIP_TUBE_MS)
          out[i] = (elapsed - flip_start) / FLIP_SEQUENCE_STEP_MS;
        break;
      }
      case SwitchAnimation::SLOT_MACHINE: {
        // counted back from the stop, so it always ends with the right digit, also if that changes meanwhile
        const uint32_t stop = REEL_FIRST_STOP_MS + i * REEL_STOP_STEP_MS;
        if (elapsed < stop)
          out[i] = (digits[i] + 10 - reel_steps_left(stop - elapsed) % 10) % 10;
        break;
      }
      default:
        break;
    }
  }
  return out;
}

/// When the whole display changes, for the effect and the faces that take turns: the option of "Show Every" (30 s, 1, 2, 5, 10, 20, 30 min),
/// and in which second of the minute. Every 30 s it is also 30 s before or after that.
constexpr bool display_effect_due(uint8_t option, uint8_t minute, uint8_t second, uint8_t at_second) {
  constexpr uint8_t MINUTES[] = {0, 1, 2, 5, 10, 20, 30};
  if (option == 0)
    return second % 30 == at_second % 30;
  return option < sizeof(MINUTES) && second == at_second && minute % MINUTES[option] == 0;
}
/// How many seconds there are at least until the next time, from 1 to 60
constexpr uint32_t seconds_to_display_effect(uint8_t option, uint8_t second, uint8_t at_second) {
  const uint32_t period = option == 0 ? 30 : 60;
  return period - (second + 60 - at_second) % period;
}

/// The digit cleaning (against cathode poisoning): burns deposits off rarely used digits with full brightness, for a limited time.
class Protection {
 public:
  /// A tube or digit out of range means all of them. `automatic`: the clock has started it, nobody else.
  void start(uint8_t tube, uint8_t digit, uint32_t duration_ms, uint32_t now, bool automatic = false) {
    this->tube_ = tube < TUBE_COUNT ? tube : TUBE_COUNT;
    this->digit_ = digit;
    this->duration_ = duration_ms;
    this->start_ = now;
    this->automatic_ = automatic;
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
  /// One that the clock has started is running
  bool is_automatic() const { return this->active_ && this->automatic_; }
  /// The only lit tube, or TUBE_COUNT for all of them
  uint8_t tube() const { return this->tube_; }
  /// The fixed digit, or all digits for 1 s each
  uint8_t digit(uint32_t now) const { return this->digit_ <= 9 ? this->digit_ : (now - this->start_) / 1000 % 10; }

 protected:
  bool active_{false};
  bool automatic_{false};
  uint8_t tube_{TUBE_COUNT};
  uint8_t digit_{BLANK};
  uint32_t duration_{0};
  uint32_t start_{0};
};

}  // namespace esphome::nixie_tubes
