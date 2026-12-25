#pragma once

#include <algorithm>
#include <cstdint>

#include "effects.h"

// What the clock shows while it starts or isn't connected. No hardware access, so that it can be tested on the PC. The reasons for the
// rules and times: docs/development/status-display.md.
namespace esphome::nixie_tubes {

enum class State : uint8_t {
  NONE,        // the normal display
  BOOT,        // all digits, right after the clock got power
  CONNECTING,  // waits for the Wi-Fi: a digit wanders over the tubes
  WIFI_LOST,   // the Wi-Fi has been gone for long: the same, for a moment once a minute
  PENDING,     // waits for Home Assistant: the end of the IP address
};

/// Instead of the last segment of the IPv4 address
constexpr int16_t NO_ADDRESS = -1;

struct StatusInputs {
  bool wifi{false};
  /// The last segment of the IPv4 address
  int16_t address{NO_ADDRESS};
  /// Home Assistant has been connected to this clock before, or is now
  bool set_up{false};
  /// The clock got power, it didn't restart by itself. Never changes.
  bool power_on{false};
};

/// What else is on the tubes
enum class Occupied : uint8_t {
  NO,         // only the time or a face
  BY_CLOCK,   // something that the clock shows by itself, or the tubes are off: no hint starts
  BY_OTHERS,  // something that goes first: no state is visible
};

class Status {
 public:
  /// Call it all the time, also while no state is visible. `second` is above 59 as long as the time is not known.
  void update(const StatusInputs &in, uint8_t second, Occupied occupied, uint32_t now) {
    if (!this->started_) {
      this->started_ = true;
      this->last_update_ = now;
      if (in.power_on)
        this->enter_(State::BOOT, false, now);
    }
    this->count_(in, now - this->last_update_);
    this->last_update_ = now;
    const bool hint_due = second == HINT_SECOND && this->second_ != HINT_SECOND && occupied == Occupied::NO;
    this->second_ = second;

    bool hint = false;
    const State next = this->get_next_(in, second <= 59, hint_due, hint);
    const uint32_t pass = (now - this->start_) / WANDER_PASS_MS;
    if (occupied == Occupied::BY_OTHERS) {
      // begins anew afterwards, but a hint is over then
      this->enter_(hint ? State::NONE : next, false, now);
      return;
    }
    // to the end of the pass, so that it never only flashes
    if (next != this->state_ && !(this->state_ == State::CONNECTING && pass == this->pass_)) {
      this->enter_(next, hint, now);
    } else {
      this->pass_ = pass;
      this->hint_ = hint;
    }
    // remembered, or it would slide in again when the milliseconds wrap around
    if (this->state_ == State::PENDING && now - this->start_ >= get_slide_duration_(this->get_address_digits_()))
      this->settled_ = true;
  }

  State get_state() const { return this->state_; }
  /// It only shows up for a moment, with a known time
  bool is_hint() const { return this->hint_; }

  // The rest is not for the state NONE
  /// The picture changes faster than the time
  bool is_moving() const { return !this->settled_; }
  void get_picture(uint32_t now, Digits &digits, Fading &fading) const {
    const uint32_t elapsed = now - this->start_;
    fading = {};
    if (this->state_ == State::BOOT) {
      digits = all_tubes(std::min<uint32_t>(elapsed / BOOT_DIGIT_MS, 9));
    } else if (this->state_ == State::PENDING) {
      digits = this->get_address_digits_();
      if (!this->settled_) {
        const uint32_t skipped = switch_duration(SwitchAnimation::SLIDE) - get_slide_duration_(digits);
        digits = switch_frame(SwitchAnimation::SLIDE, digits, skipped + elapsed);
      }
    } else {
      wander_(elapsed, digits, fading);
    }
  }
  bool is_dot_on(uint8_t dot, uint32_t now) const {
    if (this->state_ == State::PENDING)
      return (now - this->start_) / PENDING_DOT_MS % DOT_COUNT == dot;
    return this->state_ == State::BOOT;
  }

 protected:
  void enter_(State state, bool hint, uint32_t now) {
    this->state_ = state;
    this->hint_ = hint;
    this->start_ = now;
    this->pass_ = 0;
    this->settled_ = false;
    this->was_pending_ = this->was_pending_ || state == State::PENDING;
  }
  /// Stays at the end instead of starting again after 49.7 days, so that no time that is over comes back
  static uint32_t add_(uint32_t counter, uint32_t passed) { return passed > UINT32_MAX - counter ? UINT32_MAX : counter + passed; }
  void count_(const StatusInputs &in, uint32_t passed) {
    this->running_ms_ = add_(this->running_ms_, passed);
    this->without_wifi_ms_ = in.wifi ? 0 : add_(this->without_wifi_ms_, passed);
    this->had_wifi_ = this->had_wifi_ || in.wifi;
    if (in.wifi && in.address != NO_ADDRESS) {
      this->address_ = in.address;
      this->without_address_ms_ = 0;
    } else {
      this->without_address_ms_ = add_(this->without_address_ms_, passed);
      if (this->without_address_ms_ >= KEEP_ADDRESS_MS)
        this->address_ = NO_ADDRESS;
    }
    this->with_address_ms_ = this->address_ == NO_ADDRESS ? 0 : add_(this->with_address_ms_, passed);
    if (this->was_pending_)
      this->pending_ms_ = add_(this->pending_ms_, passed);
  }
  State get_next_(const StatusInputs &in, bool time_known, bool hint_due, bool &hint) {
    const bool boot = this->state_ == State::BOOT;
    if (boot && this->running_ms_ < BOOT_MS)
      return State::BOOT;
    if (!time_known) {
      this->first_connection_ = false;
      return this->address_ == NO_ADDRESS ? State::CONNECTING : State::PENDING;
    }
    // from here on a known time wins, with few exceptions
    if (boot)
      this->first_connection_ = true;
    if (this->had_wifi_ || this->running_ms_ >= BOOT_MS + CONNECTING_MS)
      this->first_connection_ = false;
    if (this->first_connection_)
      return State::CONNECTING;
    const bool pending = in.power_on && !in.set_up && this->with_address_ms_ >= WAIT_FOR_HOME_ASSISTANT_MS;
    // it goes on without the Wi-Fi for a moment, but doesn't start then
    const bool has_address = this->without_address_ms_ == 0;
    if (pending && this->pending_ms_ < PENDING_MS && (this->state_ == State::PENDING || has_address))
      return State::PENDING;
    if (this->hint_) {
      const uint32_t elapsed = this->last_update_ - this->start_;
      hint = this->state_ == State::WIFI_LOST ? elapsed < WIFI_LOST_HINT_MS : pending && elapsed < PENDING_HINT_MS;
      return hint ? this->state_ : State::NONE;
    }
    // the state is another one if the time has just become known
    if (hint_due && this->state_ == State::NONE) {
      hint = true;
      if (this->without_wifi_ms_ >= WIFI_LOST_MS)
        return State::WIFI_LOST;
      if (pending && has_address && this->running_ms_ < PENDING_HINTS_MS)
        return State::PENDING;
      hint = false;
    }
    return State::NONE;
  }
  Digits get_address_digits_() const { return number_digits(this->address_, 1); }
  /// The digits come in at once, without waiting for the dark tubes before them
  static uint32_t get_slide_duration_(const Digits &digits) {
    return std::count_if(digits.begin(), digits.end(), [](uint8_t digit) { return digit <= 9; }) *
           appear_duration(SwitchAnimation::SLIDE);
  }
  /// One lit tube goes to the right and back, with the next digit in each pass
  static void wander_(uint32_t elapsed, Digits &digits, Fading &fading) {
    const uint32_t pass = elapsed / WANDER_PASS_MS, step = elapsed % WANDER_PASS_MS / WANDER_STEP_MS;
    const bool back = pass % 2 == 1;
    const uint8_t tube = back ? TUBE_COUNT - 1 - step : step;
    const float progress = static_cast<float>(elapsed % WANDER_STEP_MS) / WANDER_FADE_MS;
    digits = all_tubes(BLANK);
    digits[tube] = pass % 10;
    if (progress >= 1.0f)
      return;
    if (step == 0 && pass > 0) {
      // it turns: the same tube goes on with the next digit
      fading.shares[tube] = progress;
      fading.old_digits[tube] = (pass - 1) % 10;
      return;
    }
    fading.levels[tube] = progress;
    if (step > 0) {
      const uint8_t last_tube = back ? tube + 1 : tube - 1;
      digits[last_tube] = digits[tube];
      fading.levels[last_tube] = 1.0f - progress;
    }
  }

  static constexpr uint32_t BOOT_DIGIT_MS = 100;
  static constexpr uint32_t BOOT_MS = 10 * BOOT_DIGIT_MS;
  static constexpr uint32_t WANDER_STEP_MS = 200;
  static constexpr uint32_t WANDER_PASS_MS = TUBE_COUNT * WANDER_STEP_MS;
  /// The first part of a step
  static constexpr uint32_t WANDER_FADE_MS = 100;
  static constexpr uint32_t PENDING_DOT_MS = 500;
  /// At most, if the time is known
  static constexpr uint32_t CONNECTING_MS = 30000;
  /// Clearly shorter than the 10 minutes after which the clock restarts without Wi-Fi, or it would never come
  static constexpr uint32_t WIFI_LOST_MS = 5 * 60000;
  /// There and back
  static constexpr uint32_t WIFI_LOST_HINT_MS = 2 * WANDER_PASS_MS;
  /// The Wi-Fi can be gone for that long before the address goes, too
  static constexpr uint32_t KEEP_ADDRESS_MS = 10000;
  /// If the time is known. Home Assistant connects within seconds if it knows the clock.
  static constexpr uint32_t WAIT_FOR_HOME_ASSISTANT_MS = 30000;
  /// If the time is known: all the time for so long, and then as hints until PENDING_HINTS_MS after the start
  static constexpr uint32_t PENDING_MS = 10 * 60000;
  static constexpr uint32_t PENDING_HINT_MS = 5000;
  static constexpr uint32_t PENDING_HINTS_MS = 60 * 60000;
  /// The nixie effect and the values start at 0 and 30, and take up to 22 s. Some slow effects take longer: no hint then.
  static constexpr uint8_t HINT_SECOND = 53;

  State state_{State::NONE};
  bool hint_{false};
  /// Of the picture
  uint32_t start_{0};
  /// The pass of CONNECTING at the last update
  uint32_t pass_{0};
  /// PENDING has slid in
  bool settled_{false};
  bool started_{false};
  uint32_t last_update_{0};
  uint8_t second_{255};
  bool had_wifi_{false};
  /// CONNECTING with a known time: only once, after BOOT
  bool first_connection_{false};
  bool was_pending_{false};
  int16_t address_{NO_ADDRESS};
  // How long something lasts, see add_()
  uint32_t running_ms_{0};
  uint32_t without_wifi_ms_{0};
  uint32_t without_address_ms_{0};
  uint32_t with_address_ms_{0};
  /// Since PENDING was there for the first time
  uint32_t pending_ms_{0};
};

}  // namespace esphome::nixie_tubes
