#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "tube_frame.h"

// A text from Home Assistant. No hardware access, so that it can be tested on the PC.
namespace esphome::nixie_tubes {

struct Text {
  Digits digits{BLANK, BLANK, BLANK, BLANK, BLANK, BLANK};
  /// The dots between tubes 2 and 3, and between tubes 4 and 5
  std::array<bool, 2> dots{};
};

/// The digit that looks like a character ("leet speak"), or BLANK if there is none
constexpr uint8_t similar_digit(char c) {
  // two characters for each digit
  constexpr std::string_view UPPER = "OOILZZEEAASSGGTTBBQQ", LOWER = "ooilzzeeaassGGttbbgq";
  if (c >= '0' && c <= '9')
    return c - '0';
  size_t position = UPPER.find(c);
  if (position == std::string_view::npos)
    position = LOWER.find(c);
  return position == std::string_view::npos ? BLANK : position / 2;
}

/// Reads digits, letters that look like digits, spaces (a dark tube) and ':' or '.' (a dot), aligned to the right. Returns false if the clock
/// can't show it: another character, more than six digits, or a dot where the clock has none.
inline bool parse_text(std::string_view text, Text &out) {
  Text result;
  uint8_t tube = TUBE_COUNT;  // the last one that is used, from the right
  for (auto it = text.rbegin(); it != text.rend(); ++it) {
    const char c = *it;
    if (c == ':' || c == '.') {
      if (tube != 2 && tube != 4)
        return false;
      bool &dot = result.dots[tube / 2 - 1];
      if (dot)
        return false;
      dot = true;
      continue;
    }
    if (tube == 0)
      return false;
    tube--;
    result.digits[tube] = similar_digit(c);
    if (result.digits[tube] == BLANK && c != ' ')
      return false;
  }
  out = result;
  return true;
}

/// What parse_choice() returns for "all"
constexpr uint8_t ALL = 255;

/// Reads one digit from `min` to `max`, or "all". Returns false for anything else.
inline bool parse_choice(std::string_view text, uint8_t min, uint8_t max, uint8_t &out) {
  if (text == "all" || text == "All") {
    out = ALL;
    return true;
  }
  if (text.size() != 1 || text[0] < '0' + min || text[0] > '0' + max)
    return false;
  out = text[0] - '0';
  return true;
}

}  // namespace esphome::nixie_tubes
