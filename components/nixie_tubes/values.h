#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "faces.h"

// What the clock can show for a while instead of the time. No hardware access, so that it can be tested on the PC.
namespace esphome::nixie_tubes {

/// What is on the tubes instead of the time or the main face
enum class Value : uint8_t { NONE, FACE, TEXT };

struct ValueList {
  static constexpr uint8_t MAX_SIZE = 10;
  std::array<Face, MAX_SIZE> faces{};
  uint8_t size{0};
};

/// Reads names separated by commas, e.g. "temperature, humidity". Returns false for an unknown or missing name, or too many.
inline bool parse_values(std::string_view text, ValueList &out) {
  struct Name {
    std::string_view name;
    Face face;
  };
  constexpr Name NAMES[] = {{"date", Face::DATE},
                            {"temperature", Face::TEMPERATURE},
                            {"pressure", Face::PRESSURE},
                            {"humidity", Face::HUMIDITY},
                            {"countdown", Face::COUNTDOWN},
                            {"percent", Face::PERCENT},
                            {"seconds_left", Face::SECONDS_LEFT},
                            {"unix_time", Face::UNIX},
                            {"binary", Face::BINARY},
                            {"count_up", Face::COUNT_UP},
                            {"noise", Face::NOISE},
                            {"number", Face::NUMBER}};
  ValueList result;
  while (true) {
    const size_t comma = text.find(',');
    std::string_view word = text.substr(0, comma);
    while (word.starts_with(' '))
      word.remove_prefix(1);
    while (word.ends_with(' '))
      word.remove_suffix(1);
    Face face = Face::TIME;
    for (const Name &name : NAMES) {
      if (name.name == word)
        face = name.face;
    }
    if (face == Face::TIME || result.size == ValueList::MAX_SIZE)
      return false;
    result.faces[result.size++] = face;
    if (comma == std::string_view::npos)
      break;
    text.remove_prefix(comma + 1);
  }
  out = result;
  return true;
}

}  // namespace esphome::nixie_tubes
