#pragma once

#include <array>
#include <cstdint>

// The part of the tube driver without hardware access, so that it can be tested on the PC.
namespace esphome::nixie_tubes {

constexpr uint8_t TUBE_COUNT = 6;
/// Any value above 9 leaves the tube dark (the original firmware uses 10).
constexpr uint8_t BLANK = 10;

/// Each tube gets one slot after the other. The brightness is the part of its slot in which it is lit.
constexpr uint16_t SLOT_US = 1000;
/// Shorter pulses may not light a digit evenly, and they flicker when an interrupt is late.
constexpr uint16_t MIN_LIT_US = 100;
/// A shorter dark time can't be switched reliably: the tube stays lit then.
constexpr uint16_t MIN_DARK_US = 20;

/// The lit time per slot for a brightness from 0 (off) to 1 (the whole slot, like the original firmware during the day).
constexpr uint16_t lit_time(float brightness) {
  if (!(brightness > 0.0f))
    return 0;
  if (brightness >= 1.0f)
    return SLOT_US;
  const auto lit = static_cast<uint16_t>(MIN_LIT_US + brightness * (SLOT_US - MIN_LIT_US));
  return lit > SLOT_US - MIN_DARK_US ? SLOT_US : lit;
}

/// The lit time of a tube that is darker than the others by a factor from 0 to 1. A lit tube never goes completely dark.
constexpr uint16_t scaled_lit_time(uint16_t lit_us, float scale) {
  if (lit_us == 0)
    return 0;
  const auto scaled = static_cast<uint16_t>(lit_us * (scale > 0.0f ? scale : 0.0f) + 0.5f);
  if (scaled < MIN_LIT_US)
    return MIN_LIT_US;
  return scaled > SLOT_US - MIN_DARK_US ? SLOT_US : scaled;
}

/// The lit time of a tube that fades out or in: `level` goes from 1 to 0. It looks even because it is squared.
constexpr uint16_t fade_lit_time(uint16_t lit_us, float level) { return level < 0.1f ? 0 : scaled_lit_time(lit_us, level * level); }

/// The part of the lit time that the new digit gets while one digit blends into the next: `level` goes from 0 to 1. The old
/// digit gets the rest, so the tube keeps its brightness. No part is shorter than MIN_LIT_US.
constexpr uint16_t crossfade_lit_time(uint16_t lit_us, float level) {
  // too dark to light both
  if (lit_us < 2 * MIN_LIT_US)
    return level < 0.5f ? 0 : lit_us;
  const auto part = static_cast<uint16_t>(lit_us * level);
  if (part < MIN_LIT_US)
    return 0;
  return lit_us - part < MIN_LIT_US ? lit_us : part;
}

/// What the 16 outputs of the shift registers are set to: bits 0-9 select the digit, bits 10-15 the tube (0 = left).
constexpr uint16_t tube_word(uint8_t tube, uint8_t digit) {
  if (tube >= TUBE_COUNT || digit > 9)
    return 0;
  return static_cast<uint16_t>((1U << digit) | (1U << (10 + tube)));
}

/// The lit time per slot of each tube
using LitTimes = std::array<uint16_t, TUBE_COUNT>;
using Digits = std::array<uint8_t, TUBE_COUNT>;

/// What the registers show next, and for how long.
struct Step {
  uint16_t word{0};
  uint16_t duration_us{0};
};

/// Goes through the tubes: lit for a part of the slot, then dark for the rest of it. Only one digit is lit at a time: while
/// one digit blends into the next, the old one comes first and then the new one.
class Multiplexer {
 public:
  /// With `only_tube` this tube is lit all the time, without multiplexing (for the cathode protection).
  Step next(const Digits &digits, const LitTimes &lit_times, uint8_t only_tube = TUBE_COUNT,
            const Digits &old_digits = {}, const LitTimes &old_lit_times = {}) {
    if (only_tube < TUBE_COUNT) {
      this->second_ = {};
      this->dark_us_ = 0;
      return {tube_word(only_tube, digits[only_tube]), SLOT_US};
    }
    if (this->second_.duration_us > 0) {
      const Step second = this->second_;
      this->second_ = {};
      return second;
    }
    if (this->dark_us_ > 0) {
      const uint16_t dark_us = this->dark_us_;
      this->dark_us_ = 0;
      return {0, dark_us};
    }
    this->tube_ = (this->tube_ + 1) % TUBE_COUNT;
    const uint16_t lit_us = lit_times[this->tube_] < SLOT_US ? lit_times[this->tube_] : SLOT_US;
    // The main loop may have changed only a part of the values yet: they must not make the slot longer, or a step too short.
    const uint16_t left_us = SLOT_US - lit_us;
    uint16_t old_us = old_lit_times[this->tube_] < left_us ? old_lit_times[this->tube_] : left_us;
    if (old_us < MIN_LIT_US)
      old_us = 0;
    if (lit_us + old_us == 0)
      return {0, SLOT_US};
    Step first{tube_word(this->tube_, digits[this->tube_]), lit_us};
    if (old_us > 0) {
      this->second_ = first;
      first = {tube_word(this->tube_, old_digits[this->tube_]), old_us};
    }
    this->dark_us_ = left_us - old_us;
    if (this->dark_us_ < MIN_DARK_US) {
      first.duration_us += this->dark_us_;
      this->dark_us_ = 0;
    }
    return first;
  }

 protected:
  uint8_t tube_{TUBE_COUNT - 1};
  /// The rest of the slot
  Step second_{};
  uint16_t dark_us_{0};
};

/// Shifts a word into the two registers, highest bit first, and shows it with the rising edge of the latch.
template<typename SetPin> void shift_out(uint16_t word, SetPin set_pin, int data, int clock, int latch) {
  set_pin(latch, false);
  for (int bit = 15; bit >= 0; bit--) {
    set_pin(data, (word >> bit) & 1);
    set_pin(clock, true);
    set_pin(clock, false);
  }
  set_pin(latch, true);
}

}  // namespace esphome::nixie_tubes
