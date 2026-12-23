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
  uint16_t word;
  uint16_t duration_us;
};

/// Goes through the tubes: lit for a part of the slot, then dark for the rest of it. Only one tube is lit at a time.
class Multiplexer {
 public:
  /// With `only_tube` this tube is lit all the time, without multiplexing (for the cathode protection).
  Step next(const Digits &digits, const LitTimes &lit_times, uint8_t only_tube = TUBE_COUNT) {
    if (only_tube < TUBE_COUNT) {
      this->dark_us_ = 0;
      return {tube_word(only_tube, digits[only_tube]), SLOT_US};
    }
    if (this->dark_us_ > 0) {
      const uint16_t dark_us = this->dark_us_;
      this->dark_us_ = 0;
      return {0, dark_us};
    }
    this->tube_ = (this->tube_ + 1) % TUBE_COUNT;
    const uint16_t lit_us = lit_times[this->tube_] < SLOT_US ? lit_times[this->tube_] : SLOT_US;
    if (lit_us == 0)
      return {0, SLOT_US};
    this->dark_us_ = SLOT_US - lit_us;
    return {tube_word(this->tube_, digits[this->tube_]), lit_us};
  }

 protected:
  uint8_t tube_{TUBE_COUNT - 1};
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
