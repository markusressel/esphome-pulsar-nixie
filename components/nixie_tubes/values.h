#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "faces.h"

// What the clock can show for a while instead of the time. No hardware access, so that it can be tested on the PC.
namespace esphome::nixie_tubes {

/// The scheduled ones come in this order
enum class Value : uint8_t { NONE, DATE, TEMPERATURE, PRESSURE, HUMIDITY, FACE, TEXT };

/// A value, or one of the faces
struct ValueChoice {
  Value value{Value::NONE};
  Face face{Face::TIME};
};

struct ValueList {
  static constexpr uint8_t MAX_SIZE = 10;
  std::array<ValueChoice, MAX_SIZE> choices{};
  uint8_t size{0};
};

/// Reads names separated by commas, e.g. "temperature, humidity". Returns false for an unknown or missing name, or too many.
inline bool parse_values(std::string_view text, ValueList &out) {
  struct Name {
    std::string_view name;
    ValueChoice choice;
  };
  constexpr Name NAMES[] = {{"date", {Value::DATE}},
                            {"temperature", {Value::TEMPERATURE}},
                            {"pressure", {Value::PRESSURE}},
                            {"humidity", {Value::HUMIDITY}},
                            {"countdown", {Value::FACE, Face::COUNTDOWN}},
                            {"percent", {Value::FACE, Face::PERCENT}},
                            {"seconds_left", {Value::FACE, Face::SECONDS_LEFT}},
                            {"unix_time", {Value::FACE, Face::UNIX}},
                            {"binary", {Value::FACE, Face::BINARY}},
                            {"count_up", {Value::FACE, Face::COUNT_UP}},
                            {"noise", {Value::FACE, Face::NOISE}},
                            {"number", {Value::FACE, Face::NUMBER}}};
  ValueList result;
  while (true) {
    const size_t comma = text.find(',');
    std::string_view word = text.substr(0, comma);
    while (word.starts_with(' '))
      word.remove_prefix(1);
    while (word.ends_with(' '))
      word.remove_suffix(1);
    ValueChoice choice;
    for (const Name &name : NAMES) {
      if (name.name == word)
        choice = name.choice;
    }
    if (choice.value == Value::NONE || result.size == ValueList::MAX_SIZE)
      return false;
    result.choices[result.size++] = choice;
    if (comma == std::string_view::npos)
      break;
    text.remove_prefix(comma + 1);
  }
  out = result;
  return true;
}

}  // namespace esphome::nixie_tubes
