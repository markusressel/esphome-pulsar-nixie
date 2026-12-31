#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

#include "effects.h"

// Other ways to show the time. No hardware access, so that they can be tested on the PC.
namespace esphome::nixie_tubes {

/// Three numbers with two digits each
constexpr Digits digit_pairs(uint8_t left, uint8_t middle, uint8_t right) {
  return {static_cast<uint8_t>(left / 10),   static_cast<uint8_t>(left % 10),  static_cast<uint8_t>(middle / 10),
          static_cast<uint8_t>(middle % 10), static_cast<uint8_t>(right / 10), static_cast<uint8_t>(right % 10)};
}

/// New ones at the end, so that the selected option survives an update.
enum class Face : uint8_t {
  TIME,          // the normal time, not from get_face()
  COUNTDOWN,     // to a date
  PERCENT,       // how much of the day is over, with four decimals
  SECONDS_LEFT,  // until midnight
  UNIX,          // the last six digits of the Unix time
  BINARY,        // hours, minutes and seconds take turns
  COUNT_UP,      // since a date
  NOISE,         // random digits
  NUMBER,        // one that somebody sets
  // these are not from get_face() either, and only change now and then
  DATE,
  TEMPERATURE,
  PRESSURE,
  HUMIDITY,
};
constexpr uint8_t FACE_COUNT = static_cast<uint8_t>(Face::HUMIDITY) + 1;
/// How long a face stays when it takes its turn, if nobody chooses something else. 6 s are enough for all parts of the binary time.
constexpr uint32_t default_face_duration(uint8_t face) { return face >= static_cast<uint8_t>(Face::DATE) ? 2000 : 6000; }

/// What NUMBER shows
struct ChosenNumber {
  uint32_t value{0};
  std::array<bool, DOT_COUNT> dots{};
};

struct Moment {
  /// Local time, always with 24 hours
  uint8_t hour, minute, second;
  /// Since the start of the second
  uint32_t milliseconds;
  /// Unix time
  uint32_t timestamp;
  /// The random digits, see NoiseDigits
  Digits noise{};
  ChosenNumber number{};
};

struct FacePicture {
  Digits digits{all_tubes(BLANK)};
  std::array<bool, DOT_COUNT> dots{};
  /// Whether the digit effect fits. Otherwise the digits change too fast for it.
  bool with_effect{true};
  /// It doesn't change with the seconds, so the digit effect has as much time as it needs
  bool steady{false};
  /// The zeros at the end of the countdown
  bool blinking{false};
};

/// Hours, minutes and seconds, or with 100 hours and more: days, hours and minutes, or with 100 days and more: only the
/// days.
inline void show_duration(uint32_t seconds, FacePicture &out) {
  const uint32_t minutes = seconds / 60, hours = minutes / 60, days = hours / 24;
  if (days >= 100) {
    out.digits = number_digits(days, 1);
    return;
  }
  out.dots = {true, true};
  out.digits =
      hours >= 100 ? digit_pairs(days, hours % 24, minutes % 60) : digit_pairs(hours, minutes % 60, seconds % 60);
}

/// A date that doesn't fit gets the nearest one: 1970 or 2106
constexpr uint32_t to_timestamp(int64_t seconds) { return std::clamp<int64_t>(seconds, 0, UINT32_MAX); }

/// How long the zeros blink at the end of the countdown
constexpr int64_t COUNTDOWN_END_S = 60;

/// Returns false a minute after the end.
inline bool countdown_face(const Moment &moment, uint32_t target, FacePicture &out) {
  const int64_t left = static_cast<int64_t>(target) - moment.timestamp;
  if (left <= -COUNTDOWN_END_S)
    return false;
  if (left <= 0) {
    out.with_effect = false;
    out.blinking = true;
    if (moment.milliseconds < 500) {
      out.digits = all_tubes(0);
      out.dots = {true, true};
    }
    return true;
  }
  show_duration(left, out);
  return true;
}

/// Returns false without a start (0), and before it.
inline bool count_up_face(const Moment &moment, uint32_t start, FacePicture &out) {
  if (start == 0 || moment.timestamp < start)
    return false;
  show_duration(moment.timestamp - start, out);
  return true;
}

/// Six bits. The dots tell what it is: the left one for the hours, both for the minutes, the right one for the seconds.
inline FacePicture binary_face(const Moment &moment) {
  const uint8_t turn = moment.second / 2 % 3;
  const uint8_t value = turn == 0 ? moment.hour : turn == 1 ? moment.minute : moment.second;
  FacePicture out;
  for (uint8_t i = 0; i < TUBE_COUNT; i++)
    out.digits[i] = value >> (TUBE_COUNT - 1 - i) & 1;
  out.dots = {turn < 2, turn > 0};
  return out;
}

/// Without zeros in front, except after a dot that is lit and right before it: 0.05
constexpr FacePicture number_face(const ChosenNumber &number) {
  FacePicture out;
  out.digits = number_digits(number.value, number.dots[0] ? 5 : number.dots[1] ? 3 : 1);
  out.dots = number.dots;
  out.steady = true;
  return out;
}

/// Returns false if there is nothing to show: for the normal time, after the end of the countdown, and before the start of
/// the count up.
inline bool get_face(Face face, const Moment &moment, uint32_t countdown_target, uint32_t count_up_start, FacePicture &out) {
  const uint32_t second_of_day = moment.hour * 3600 + moment.minute * 60 + moment.second;
  out = {};
  switch (face) {
    case Face::COUNTDOWN:
      return countdown_face(moment, countdown_target, out);
    case Face::PERCENT:
      // the last digit changes every 86.4 ms. The next second can come a bit late: it waits for it.
      out.digits = number_digits((second_of_day * 1000 + std::min<uint32_t>(moment.milliseconds, 999)) * 10 / 864, 6);
      out.dots = {true, true};
      out.with_effect = false;
      return true;
    case Face::SECONDS_LEFT:
      out.digits = number_digits(86400 - second_of_day, 1);
      return true;
    case Face::UNIX:
      out.digits = number_digits(moment.timestamp % 1000000, 6);
      return true;
    case Face::BINARY:
      out = binary_face(moment);
      return true;
    case Face::COUNT_UP:
      return count_up_face(moment, count_up_start, out);
    case Face::NOISE:
      out.digits = moment.noise;
      // each tube has its own one
      out.with_effect = false;
      return true;
    case Face::NUMBER:
      out = number_face(moment.number);
      return true;
    default:
      return false;
  }
}

}  // namespace esphome::nixie_tubes
