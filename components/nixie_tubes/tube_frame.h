#pragma once

#include <array>
#include <cstdint>

// The part of the tube driver without hardware access, so that it can be tested on the PC.
namespace esphome::nixie_tubes {

constexpr uint8_t TUBE_COUNT = 6;
/// Any value above 9 leaves the tube dark (the original firmware uses 10).
constexpr uint8_t BLANK = 10;

enum class Level : uint8_t { OFF, DIMMED, FULL };

/// What the 16 outputs of the shift registers are set to: bits 0-9 select the digit, bits 10-15 the tube (0 = left).
constexpr uint16_t tube_word(uint8_t tube, uint8_t digit) {
  if (tube >= TUBE_COUNT || digit > 9)
    return 0;
  return static_cast<uint16_t>((1U << digit) | (1U << (10 + tube)));
}

/// Which word to show in each 1 ms slot. Only one tube is lit at a time, like in the original firmware:
/// FULL lights a tube in every slot, DIMMED leaves two dark slots after each lit one.
class Multiplexer {
 public:
  uint16_t next(const std::array<uint8_t, TUBE_COUNT> &digits, Level level) {
    if (level == Level::OFF) {
      this->dark_slots_ = 0;
      return 0;
    }
    if (level == Level::DIMMED && this->dark_slots_ > 0) {
      this->dark_slots_--;
      return 0;
    }
    this->tube_ = (this->tube_ + 1) % TUBE_COUNT;
    this->dark_slots_ = 2;
    return tube_word(this->tube_, digits[this->tube_]);
  }

 protected:
  uint8_t tube_{TUBE_COUNT - 1};
  uint8_t dark_slots_{0};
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
