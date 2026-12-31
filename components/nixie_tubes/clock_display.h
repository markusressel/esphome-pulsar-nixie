#pragma once

#include <cmath>
#include <optional>

#include "ambient.h"
#include "effects.h"
#include "faces.h"
#include "noise.h"
#include "status.h"
#include "text.h"
#include "values.h"

// Decides what the clock shows. No hardware access: NixieTubes only passes the result on to the timer.
namespace esphome::nixie_tubes {

enum class PressureUnit : uint8_t { MBAR, MMHG, INHG };
enum class TemperatureUnit : uint8_t { CELSIUS, FAHRENHEIT };
/// When the dots light up, for the duration of set_dots_duration()
enum class DotsMode : uint8_t {
  EVERY_2_SECONDS,
  EVERY_SECOND,
  STEADY,
  OFF,
  PENDULUM,  // the left one in one second, the right one in the next
  BLIP,      // for a moment, every second
};
/// Of the hours in the time. AUTOMATIC: like most clocks, 09:05 with 24 hours and 9:05 with 12.
enum class LeadingZero : uint8_t { AUTOMATIC, SHOW, HIDE };
enum class DateFormat : uint8_t { DAY_FIRST, MONTH_FIRST };

struct Picture {
  Digits digits;
  LitTimes lit_us;
  /// The only lit tube, or TUBE_COUNT for the normal multiplexing
  uint8_t only_tube;
  /// While one digit blends into the next: the old digits, and their lit time in addition to that of the new ones
  Digits old_digits{all_tubes(BLANK)};
  LitTimes old_lit_us{};
  /// Lit by the digit cleaning
  bool cleaning{false};
};

class ClockDisplay {
 public:
  /// Where the random numbers of the noise face, show_random(), the candles and the Geiger counter come from
  void set_random_source(uint32_t (*source)()) { this->random_.set_source(source); }
  /// Local time with 24 hours. Some faces need the Unix time too.
  void set_time(uint8_t hour, uint8_t minute, uint8_t second, uint32_t now, uint32_t timestamp = 0) {
    this->moment_ = {hour, minute, second, 0, timestamp};
    Digits digits = this->get_time_digits_(hour, minute, second);
    const bool new_second = second != this->second_;
    if (!new_second && digits == this->time_)
      return;
    if (new_second) {
      // so that it comes with other digits each time
      if (!this->is_noise_shown_())
        this->noise_.draw(now, this->random_);
      this->second_ = second;
      this->second_start_ = now;
    }
    this->time_ = digits;
    if (new_second && !this->is_timer_shown_())
      this->ahead_ = false;
    // the time comes back by itself after the values and the timer
    if (this->value_ != Value::NONE || this->timer_active_)
      return;
    const bool due = new_second && display_effect_due(this->display_interval_, minute, second, this->display_second_);
    if (due) {
      this->turn_left_ = this->faces_per_turn_;
      this->turn_first_ = Face::TIME;
      if (this->show_next_value_(now))
        return;
    }
    const bool whole_display = due && this->display_effect_ != Effect::NONE;
    FacePicture face;
    const bool is_face = this->get_main_face_(now, face);
    // The same is on the tubes before and after it, so the digits can go on changing with their own effect. These two would end with
    // digits of an old second otherwise, also without a digit effect.
    const bool over_time = this->digit_effect_ != Effect::NONE || this->display_effect_ == Effect::DECODE ||
                           this->display_effect_ == Effect::RUBBER_BAND;
    if (whole_display && over_time) {
      this->effect_over_time_ = this->display_effect_;
      this->effect_over_time_start_ = now;
    }
    if (whole_display && !over_time) {
      this->show_(is_face ? face.digits : digits, this->display_effect_, true, now, true);
    } else if (!is_face && !this->animation_.is_whole_display_running(now) && !this->format_changed_ &&
               !this->format_effect_) {
      // does nothing if show_next_() was right. get_picture() updates the faces, and the time after a longer effect
      this->show_(digits, this->get_late_effect_(digits), false, now);
    }
  }
  /// The time is not known
  void clear(uint32_t now) {
    this->time_ = all_tubes(BLANK);
    this->second_ = UNKNOWN;
    this->day_ = 0;
    // these don't need the time
    if (this->value_ == Value::TEXT || this->requested_ || this->timer_active_)
      return;
    this->value_ = Value::NONE;
    this->effect_over_time_ = Effect::NONE;
    this->show_(this->time_, Effect::NONE, false, now);
  }

  /// What the clock shows instead of the time. It comes with the effect of the whole display, if there is one.
  void set_face(Face face, uint32_t now) {
    if (face == this->face_)
      return;
    this->face_ = face;
    // otherwise it comes later by itself
    if (this->display_effect_ != Effect::NONE && this->second_ != UNKNOWN && this->value_ == Value::NONE &&
        !this->timer_active_)
      this->show_time_again_(now);
  }
  /// The faces that take turns instead of the time or the main face, as often as set_display_interval() says
  void set_extra_face(Face face, bool on) { this->extra_faces_[static_cast<uint8_t>(face)] = on; }
  void set_extra_face_duration(Face face, uint16_t seconds) { this->extra_face_durations_[static_cast<uint8_t>(face)] = seconds * 1000; }
  /// How many of them come one after the other. Each one only once.
  void set_faces_per_turn(uint8_t count) { this->faces_per_turn_ = count; }
  /// Unix time
  void set_countdown_target(uint32_t timestamp) { this->countdown_target_ = timestamp; }
  void set_count_up_start(uint32_t timestamp) { this->count_up_start_ = timestamp; }
  /// Up to 999999
  void set_number(uint32_t value) { this->number_.value = value; }
  void set_number_dot(uint8_t dot, bool on) { this->number_.dots[dot] = on; }
  /// Without them the last two tubes and the dot before them stay dark
  void set_show_seconds(bool show) {
    this->show_seconds_ = show;
    this->update_format_();
  }
  void set_dots_mode(DotsMode mode) { this->dots_mode_ = mode; }
  /// The same for the faces. Without a mode each face has its own dots.
  void set_face_dots_mode(std::optional<DotsMode> mode) { this->face_dots_mode_ = mode; }
  /// From the change of the second. 1000 ms are the whole second.
  void set_dots_duration(uint32_t duration_ms) { this->dots_duration_ = duration_ms; }
  /// Whether blinking dots get bright and dark softly. Like the effects of the digits, a fade ends when the dots would switch without
  /// it. BLIP is always bright at once and fades out afterwards: it shows exactly when the second changes.
  void set_dots_fade_in(bool fade) { this->dots_fade_in_ = fade; }
  void set_dots_fade_out(bool fade) { this->dots_fade_out_ = fade; }
  /// Shorter if the dots aren't lit or dark for that long
  /// 100 % are as long as a new digit takes to come in with the digit effect, so that both also start together
  void set_dots_fade_length(uint16_t percent) { this->dots_fade_percent_ = percent; }
  void set_twelve_hours(bool twelve_hours) {
    this->twelve_hours_ = twelve_hours;
    this->update_format_();
  }
  /// Without it the first tube stays dark
  void set_leading_zero(LeadingZero leading_zero) {
    this->leading_zero_ = leading_zero;
    this->update_format_();
  }

  /// Counts down instead of the time, also while the tubes are off. A text shows up in between, the values wait. Returns
  /// false and changes nothing if the clock can't show the duration.
  bool start_timer(uint32_t seconds, uint32_t now) {
    if (seconds == 0 || seconds > MAX_TIMER_S)
      return false;
    this->timer_active_ = true;
    this->timer_ended_ = false;
    this->timer_start_ = now;
    this->timer_duration_ = seconds * 1000;
    // the last command wins, also over a text without an end
    this->show_time_again_(now);
    return true;
  }
  /// Also ends the zeros and the alarm after it
  void stop_timer(uint32_t now) {
    if (!this->timer_active_)
      return;
    this->timer_active_ = false;
    if (this->value_ == Value::NONE)
      this->show_time_again_(now);
  }
  /// How long the zeros stay
  void set_timer_end(uint32_t duration_ms) { this->timer_end_ms_ = duration_ms; }
  void set_timer_blink(bool blink) { this->timer_blink_ = blink; }
  /// Until the time comes back, so also during the alarm
  bool is_timer_active() const { return this->timer_active_; }
  /// Returns true once when the timer has run out: time for the alarm. Shows zeros for a while and then the time.
  bool update_timer(uint32_t now) {
    if (!this->timer_active_)
      return false;
    const uint32_t elapsed = now - this->timer_start_;
    if (this->timer_ended_) {
      if (elapsed >= this->timer_end_ms_)
        this->stop_timer(now);
      return false;
    }
    if (elapsed < this->timer_duration_)
      return false;
    this->timer_ended_ = true;
    this->timer_start_ = now;
    return true;
  }

  /// Shows a text (see parse_text()) instead of the time and the values, for the duration or with 0 until the next text.
  /// An empty text brings the time back. Returns false and changes nothing if the clock can't show it.
  bool show_text(std::string_view text, uint32_t duration_ms, uint32_t now) {
    Text parsed;
    if (!parse_text(text, parsed))
      return false;
    if (text.empty()) {
      if (this->value_ == Value::TEXT)
        this->show_time_again_(now);
      return true;
    }
    // a new text only changes the digits that differ
    const bool update = this->value_ == Value::TEXT;
    this->requested_ = false;
    this->value_ = Value::TEXT;
    this->value_start_ = now;
    this->text_duration_ = duration_ms;
    this->text_dots_ = parsed.dots;
    this->show_(parsed.digits, update ? this->digit_effect_ : this->display_effect_, !update, now);
    return true;
  }

  /// Shows a random number from `min` to `max`, both included, like show_text(). It always comes with "Decode": the digits roll and lock
  /// in one after the other. Returns nothing and changes nothing if that is not possible.
  std::optional<uint32_t> show_random(int32_t min, int32_t max, uint32_t duration_ms, uint32_t now) {
    if (min < 0 || max < min || max > MAX_NUMBER)
      return std::nullopt;
    const uint32_t count = max - min + 1;
    // the last numbers would make some results more likely than others
    const uint32_t limit = UINT32_MAX - UINT32_MAX % count;
    uint32_t noise = this->random_.next();
    while (noise >= limit)
      noise = this->random_.next();
    const uint32_t number = min + noise % count;
    this->requested_ = false;
    this->value_ = Value::TEXT;
    this->value_start_ = now;
    this->text_duration_ = duration_ms > 0 ? this->animation_.get_duration(Effect::DECODE) + duration_ms : 0;
    this->text_dots_ = {};
    this->show_(number_digits(number, 1), Effect::DECODE, true, now, true);
    return number;
  }

  /// Shows values once, one after the other for the duration (see parse_values() for the names), also if they are switched off
  /// for the schedule. An empty list ends it. Returns false and changes nothing if a name or value is unknown or can't be shown.
  bool show_values(std::string_view names, uint32_t duration_ms, uint32_t now) {
    if (names.empty()) {
      if (this->requested_)
        this->show_time_again_(now);
      return true;
    }
    ValueList list;
    if (!parse_values(names, list))
      return false;
    for (uint8_t i = 0; i < list.size; i++) {
      FacePicture picture;
      if (!this->get_face_(list.faces[i], now, picture))
        return false;
    }
    this->requested_ = true;
    this->request_ = list;
    this->request_position_ = 0;
    this->request_duration_ = duration_ms;
    this->show_value_(list.faces[0], now);
    return true;
  }

  /// From 0 (off) to 1. While the light fades, `target` is where it goes to.
  void set_brightness(float brightness, float target) {
    this->lit_us_ = lit_time(brightness);
    this->target_lit_us_ = lit_time(target);
    if (this->lit_us_ == this->target_lit_us_)
      this->skip_fade_ = this->wake_up_fade_ = false;
    // the light has already squared it
    this->wake_up_level_ = brightness > 0.0f && target > 0.0f ? std::sqrt(std::min(brightness / target, 1.0f)) : 0.0f;
  }
  void set_brightness(float brightness) { this->set_brightness(brightness, brightness); }
  /// Switches the tubes on or off with an animation. Call it before set_brightness(): falling asleep fades from the
  /// brightness the tubes had.
  void set_awake(bool awake, uint32_t now) {
    if (awake == this->awake_)
      return;
    const uint16_t lit_us = this->get_lit_time_(now);
    // turning around in the middle of the other animation continues from there
    const float left = this->get_switch_time_left_(now);
    // they are on while the tubes wake up, so also when that is interrupted
    FacePicture face;
    const DotsMode mode = this->get_shown_face_(now, face) ? this->face_dots_mode_.value_or(this->dots_mode_) : this->dots_mode_;
    this->switch_dots_light_ = awake || left > 0.0f ? 1.0f : this->get_blink_light_(mode, 0, now);
    // "Flicker" is different every time, but not when it turns around
    if (left <= 0.0f)
      this->switch_seed_ = scramble(now);
    this->awake_ = awake;
    const uint32_t duration = this->get_switch_duration_();
    this->switch_start_ = now - static_cast<uint32_t>(left * duration);
    this->switching_ = true;
    this->skip_fade_ = awake && !this->wake_fade_;
    this->wake_up_fade_ = awake && this->wake_fade_;
    this->sleep_lit_us_ = lit_us;
    this->sleep_time_left_ = 1.0f - left;
  }
  void set_wake_animation(SwitchAnimation animation) { this->wake_animation_ = animation; }
  void set_sleep_animation(SwitchAnimation animation) { this->sleep_animation_ = animation; }
  /// Whether the brightness fades meanwhile, or the tubes have their full brightness from the start or until the end
  void set_wake_fade(bool fade) { this->wake_fade_ = fade; }
  void set_sleep_fade(bool fade) { this->sleep_fade_ = fade; }
  /// Whether each digit and dot fades when it appears or disappears in the animation
  void set_wake_digit_fade(bool fade) { this->wake_digit_fade_ = fade; }
  void set_sleep_digit_fade(bool fade) { this->sleep_digit_fade_ = fade; }
  /// In percent of the normal speed: the wake-up and sleep animations, and the effects while the clock runs
  void set_switch_speed(uint16_t percent) { this->switch_speed_.set_percent(percent); }
  void set_effect_speed(uint16_t percent) {
    this->animation_.set_speed(percent);
    this->noise_.set_speed(percent);
  }
  /// Makes a tube darker than the others, from 0 to 1. Evens out differences between the tubes.
  void set_tube_scale(uint8_t tube, float scale) {
    if (tube < TUBE_COUNT)
      this->tube_scales_[tube] = scale;
  }
  /// The shortest pulse in us while the brightness changes in a fade or an effect. Shorter ones look smoother, as long as
  /// the tubes still light up evenly.
  void set_fade_minimum(uint16_t min_us) { this->fade_min_us_ = std::clamp(min_us, MIN_PULSE_US, MIN_LIT_US); }
  /// The brightness of the dots compared to the tubes, from 0 to 1
  void set_dots_scale(float scale) { this->dots_scale_ = scale; }

  /// Every time the time changes, on the digits that change. It ends when the second changes.
  void set_digit_effect(Effect effect) { this->digit_effect_ = effect; }
  /// On the whole display, when it is due and before and after the values
  void set_display_effect(Effect effect) { this->display_effect_ = effect; }
  /// How often: see display_effect_due()
  void set_display_interval(uint8_t option) { this->display_interval_ = option; }
  /// In which second of the minute, from 0 to 59
  void set_display_second(uint8_t second) { this->display_second_ = second; }

  /// Changes the brightness of the steady picture now and then, see ambient.h
  void set_ambient(AmbientEffect effect, bool on, uint32_t now) { this->ambient_.set(effect, on, now); }
  void set_wave_direction(WaveDirection direction, uint32_t now) { this->ambient_.set_wave_direction(direction, now); }
  void set_ambient_speed(AmbientEffect effect, uint16_t percent, uint32_t now) { this->ambient_.set_speed(effect, percent, now); }
  void set_ambient_interval(AmbientEffect effect, uint16_t seconds, uint32_t now) { this->ambient_.set_interval(effect, seconds, now); }

  /// Light that moves all the time, see noise.h
  void set_candles(bool on) { this->candles_.set_on(on); }
  void set_candles_intensity(uint16_t percent) { this->candles_.set_intensity(percent); }
  void set_candles_draft(uint16_t percent) { this->candles_.set_draft(percent); }
  void set_geiger(bool on) { this->geiger_.set_on(on); }
  void set_geiger_rate(uint16_t per_minute) { this->geiger_.set_rate(per_minute); }
  void set_geiger_intensity(uint16_t percent) { this->geiger_.set_intensity(percent); }

  /// Values that are shown for 2 s each when the whole display is due. An unknown value (NaN) is left out.
  void set_date_format(DateFormat format) { this->date_format_ = format; }
  /// The year can have two or four digits
  void set_date(uint8_t day, uint8_t month, uint16_t year) {
    this->day_ = day;
    this->month_ = month;
    this->year_ = year % 100;
  }
  /// A temperature below 0 is left out too: the tubes have no minus sign.
  void set_temperature_unit(TemperatureUnit unit) { this->temperature_unit_ = unit; }
  void set_temperature(float celsius) { this->temperature_ = celsius; }
  void set_pressure_unit(PressureUnit unit) { this->pressure_unit_ = unit; }
  void set_pressure(float hectopascal) { this->pressure_ = hectopascal; }
  void set_humidity(float percent) { this->humidity_ = percent; }

  /// Whether the clock shows its state while it starts or isn't connected, see status.h
  void set_status_display(bool show) { this->status_display_ = show; }
  /// Call it all the time, after set_time() or clear(), also while the display of the state is off
  void update_status(const StatusInputs &inputs, uint32_t now) {
    const bool was_shown = this->is_status_shown_(), was_hint = this->status_.is_hint();
    this->status_.update(inputs, this->second_, this->get_occupied_(now), now);
    if (was_shown && !this->is_status_shown_())
      this->bring_time_in_(was_hint, now);
  }
  /// What is on the tubes, or would be if they were on. NONE is everything else.
  State get_shown_state() const { return this->is_status_hidden_() ? State::NONE : this->status_.get_state(); }

  /// Shows the same digit on all tubes and the dots all the time, to compare their brightness.
  void set_calibrating(bool calibrating) { this->calibrating_ = calibrating; }
  bool is_calibrating() const { return this->calibrating_; }

  /// Lights the tubes with full brightness, also when they are switched off. Out of range means all tubes or digits.
  void start_protection(uint8_t tube, uint8_t digit, uint32_t duration_ms, uint32_t now) {
    this->protection_.start(tube, digit, duration_ms, now);
  }
  /// The same for an action of Home Assistant: tube "1" to "6", digit "0" to "9", or "all". Returns false and changes nothing
  /// if a value is not possible.
  bool request_protection(std::string_view tube, std::string_view digit, int32_t minutes, uint32_t now) {
    uint8_t tube_number, digit_number;
    if (!parse_choice(tube, 1, TUBE_COUNT, tube_number) || !parse_choice(digit, 0, 9, digit_number) || minutes < 1 ||
        minutes > MAX_PROTECTION_MINUTES)
      return false;
    this->start_protection(tube_number == ALL ? TUBE_COUNT : tube_number - 1, digit_number, minutes * 60000, now);
    return true;
  }
  /// Also ends an automatic run. The next one waits longer then: somebody wants to see the time.
  void stop_protection(uint32_t now) {
    if (this->protection_.is_automatic())
      this->start_rest_(REST_AFTER_STOP_MS, now);
    this->protection_.stop();
  }
  bool is_protecting() const { return this->protection_.is_active(); }

  /// The clock cleans neglected digits by itself, see clean_if_neglected()
  void set_automatic_cleaning(bool automatic) { this->automatic_cleaning_ = automatic; }
  /// From how much neglect on
  void set_cleaning_threshold(float hours) { this->cleaning_threshold_ = hours; }
  /// How much neglect an automatic run takes away. None starts with less, or a part of it would only wear the tube.
  void set_neglect_per_run(float hours) { this->neglect_per_run_ = hours; }
  /// For automations, while somebody is in the room: ends an automatic run and starts none. Ends by itself after 24 h, so that
  /// a dead automation can't block the cleaning for good. Another call with true starts the 24 h anew.
  void set_cleaning_prevented(bool prevented, uint32_t now) {
    this->prevented_ = prevented;
    this->prevented_start_ = now;
  }
  bool is_cleaning_prevented() const { return this->prevented_; }
  /// Cleans the digit for a minute if it is neglected enough and nothing speaks against it. Call it with the most neglected
  /// digit right after the counters have changed: old ones would clean the same digit again.
  void clean_if_neglected(uint8_t tube, uint8_t digit, double neglect_hours, uint32_t now) {
    if (neglect_hours >= std::max(this->cleaning_threshold_, this->neglect_per_run_) && !this->is_resting_() && !this->is_protecting() &&
        this->is_automatic_cleaning_allowed_())
      this->protection_.start(tube, digit, AUTOMATIC_CLEANING_MS, now, true);
  }

  /// Something with an end is running that a restart would lose: the timer, a digit cleaning by hand, or what is shown on cue.
  /// The clock repeats an automatic cleaning by itself.
  bool is_busy() const {
    return this->is_showing_with_end_() || (this->is_protecting() && !this->protection_.is_automatic());
  }

  Picture get_picture(uint32_t now) {
    if (this->is_value_over_(now) && !this->show_next_value_(now))
      this->show_time_again_(now);
    // set_time() does this for the time and the faces
    if (this->is_timer_shown_() && now - this->ahead_start_ >= this->ahead_duration_)
      this->ahead_ = false;
    // The tubes have to know where they stop. An effect would show them other digits, so there is none meanwhile.
    const SwitchAnimation animation = this->get_switch_animation_();
    const bool rolling = (animation == SwitchAnimation::SLOT_MACHINE || animation == SwitchAnimation::CATHODE_ORDER) &&
                         this->get_switch_time_left_(now) > 0.0f;
    // the effect of the whole display plays to its end
    if (!this->ahead_ && !this->animation_.is_whole_display_running(now)) {
      this->show_format_(now);
      if (!this->format_changed_ && !this->format_effect_) {
        this->show_current_(now);
        if (!rolling)
          this->show_next_(now);
      }
    }
    if (rolling) {
      this->animation_.finish();
      this->effect_over_time_ = Effect::NONE;
    }
    Picture picture{this->animation_.update(now), {}, TUBE_COUNT};
    Fading fading = this->animation_.get_fading(now);
    if (this->is_noise_shown_() && !rolling && !this->animation_.is_running()) {
      this->noise_.update(this->digit_effect_, now, this->random_);
      this->noise_.get_picture(now, picture.digits, fading);
      // where an effect of the whole display starts from
      this->show_(this->noise_.get_digits(), Effect::NONE, false, now);
    } else {
      this->noise_.pause(now);
    }
    if (effect_over_picture(this->effect_over_time_, this->animation_.get_position(this->effect_over_time_start_, now),
                            picture.digits, fading, scramble(this->effect_over_time_start_)))
      this->effect_over_time_ = Effect::NONE;
    const bool blinked_off = this->is_blinked_off_(now);
    if (blinked_off)
      picture.digits = all_tubes(BLANK);
    this->update_automatic_cleaning_(now);
    this->candles_.update(now, this->random_);
    if (this->protection_.update(now)) {
      this->ambient_.pause(now);
      this->update_geiger_({}, 1.0f, now);
      picture.digits = all_tubes(this->protection_.digit(now));
      picture.lit_us.fill(SLOT_US);
      picture.only_tube = this->protection_.tube();
      picture.cleaning = true;
      return picture;
    }
    if (this->calibrating_)
      picture.digits = all_tubes(CALIBRATION_DIGIT);
    const bool status = this->is_status_shown_();
    if (status)
      this->status_.get_picture(now, picture.digits, fading);
    this->switching_ = this->get_switch_time_left_(now) > 0.0f;
    picture.digits = this->get_switch_frame_(picture.digits, now);
    // these pictures replace the digits of the effect
    if (blinked_off || this->calibrating_ || (this->switching_ && !status))
      fading = {};
    if (this->switching_) {
      for (uint8_t i = 0; i < TUBE_COUNT; i++)
        fading.levels[i] *= this->get_appear_level_(tube_start(this->get_switch_animation_(), i, this->switch_seed_), i, now);
    }
    picture.old_digits = fading.old_digits;
    const Light light = this->get_light_(now);
    // a tube can't get brighter than with its whole slot, so there is less room in bright light
    const float room = light.lit_us > 0 ? static_cast<float>(SLOT_US) / light.lit_us : 1.0f;
    const float glow_gain = std::min(GLOW_GAIN, room);
    this->update_ambient_(picture.digits, room, now);
    for (uint8_t i = 0; i < TUBE_COUNT; i++) {
      const float ambient = this->ambient_.get_level(i, now) * this->geiger_.get_level(i, now) *
                            this->get_candle_level_(i, light.lit_us * this->tube_scales_[i]);
      const uint16_t tube_us =
          scaled_lit_time(light.lit_us, this->tube_scales_[i] * std::max(1.0f + fading.glow[i] * (glow_gain - 1.0f), ambient));
      const uint16_t dimmed_us = dimmed_lit_time(tube_us, ambient, this->fade_min_us_);
      const uint16_t faded_us = fade_lit_time(dimmed_us, light.level * fading.levels[i], this->fade_min_us_);
      picture.lit_us[i] = crossfade_lit_time(faded_us, fading.shares[i], this->fade_min_us_);
      picture.old_lit_us[i] = faded_us - picture.lit_us[i];
    }
    return picture;
  }
  /// The PWM level of a dot (0: between tubes 2 and 3, 1: between tubes 4 and 5), from 0 to 1. They blink with the
  /// seconds (see set_dots_mode()), are off while a value is shown, and steady in a date and a text. A state has its own
  /// dots. They take part in the wake-up and sleep animations.
  float get_dot_level(uint8_t dot, uint32_t now) const {
    if (this->is_protecting())
      return 0.0f;
    float light = this->is_status_shown_() ? this->status_.is_dot_on(dot, now) : this->get_dot_light_(dot, now);
    if (this->calibrating_)
      light = 1.0f;
    if (light <= 0.0f)
      return 0.0f;
    const uint32_t start = dot_start(this->get_switch_animation_(), dot, this->switch_seed_);
    const float level = light * this->get_appear_level_(start, TUBE_COUNT + dot, now);
    // squared like the fade of the tubes
    const float candle = this->get_candle_level_(TUBE_COUNT + dot, this->get_light_(now).lit_us);
    return level * level * candle * this->dots_scale_ * this->get_lit_time_(now) / SLOT_US;
  }
  bool is_lit(uint32_t now) const { return this->is_protecting() || this->get_lit_time_(now) > 0; }
  /// The picture changes faster than the time
  bool is_animating() const {
    return this->animation_.is_running() || this->noise_.is_running() || this->effect_over_time_ != Effect::NONE || this->switching_ ||
           this->ambient_.is_running() || (this->awake_ && this->is_status_shown_() && this->status_.is_moving());
  }

 protected:
  /// By something that somebody has started, by an automatic cleaning, or because the display of the state is off
  bool is_status_hidden_() const {
    return !this->status_display_ || this->timer_active_ || this->requested_ || this->value_ == Value::TEXT || this->calibrating_ ||
           this->is_protecting();
  }
  bool is_status_shown_() const { return this->get_shown_state() != State::NONE; }
  Occupied get_occupied_(uint32_t now) const {
    if (this->is_status_hidden_())
      return Occupied::BY_OTHERS;
    const bool only_time = this->awake_ && !this->switching_ && this->value_ == Value::NONE &&
                           this->effect_over_time_ == Effect::NONE && !this->animation_.is_whole_display_running(now);
    return only_time ? Occupied::NO : Occupied::BY_CLOCK;
  }
  /// `room` is how many times brighter a tube can get
  void update_ambient_(const Digits &digits, float room, uint32_t now) {
    if (!this->ambient_.is_active() && !this->geiger_.is_on()) {
      this->update_geiger_({}, room, now);
      return;
    }
    std::array<bool, TUBE_COUNT> lit;
    std::transform(digits.begin(), digits.end(), lit.begin(), [](uint8_t digit) { return digit <= 9; });
    FacePicture face;
    const bool blinking =
        this->is_timer_shown_() ? this->timer_ended_ && this->timer_blink_ : this->get_shown_face_(now, face) && face.blinking;
    // only over a steady picture. An effect on the digits that change goes together with it.
    if (!this->awake_ || this->switching_ || this->lit_us_ == 0 || this->lit_us_ != this->target_lit_us_ || this->calibrating_ ||
        this->is_status_shown_() || this->effect_over_time_ != Effect::NONE || this->animation_.is_whole_display_running(now) || blinking ||
        std::find(lit.begin(), lit.end(), true) == lit.end()) {
      this->ambient_.pause(now);
      lit = {};
    } else {
      this->ambient_.play(lit, room, now);
      if (this->ambient_.is_running())
        lit = {};
    }
    this->update_geiger_(lit, room, now);
  }
  /// Without a `lit` tube no new flash starts
  void update_geiger_(const std::array<bool, TUBE_COUNT> &lit, float room, uint32_t now) {
    this->geiger_.update(lit, room, now, this->random_);
  }
  /// Of a tube, or of TUBE_COUNT + a dot. All of them have the same light in the calibration. `lit_us` is the light without the candle.
  float get_candle_level_(uint8_t light, float lit_us) const {
    return this->calibrating_ ? 1.0f : this->candles_.get_level(light, lit_us, this->fade_min_us_);
  }
  /// The wake animation without its fade of the brightness, when the time comes back after a state
  void bring_time_in_(bool after_hint, uint32_t now) {
    if (!this->awake_ || this->wake_animation_ == SwitchAnimation::NONE)
      return;
    // not over the end of the minute, and not into the next nixie effect or face
    const uint32_t left_ms =
        std::min<uint32_t>(60 - this->second_, seconds_to_display_effect(this->display_interval_, this->second_, this->display_second_)) * 1000;
    if (after_hint && now - this->second_start_ + this->get_switch_duration_() >= left_ms)
      return;
    this->switch_dots_light_ = 1.0f;
    this->switch_seed_ = scramble(now);
    this->switch_start_ = now;
    this->switching_ = true;
  }
  /// The timer, or what is shown on cue. A text without an end doesn't count.
  bool is_showing_with_end_() const {
    return this->timer_active_ || this->requested_ || (this->value_ == Value::TEXT && this->text_duration_ > 0);
  }
  /// For the start of an automatic run, and all the time while it is running
  bool is_automatic_cleaning_allowed_() const {
    return this->automatic_cleaning_ && !this->prevented_ && !this->calibrating_ && !this->is_showing_with_end_();
  }
  /// The rest between two runs is there for the time, so it doesn't matter while the tubes are off
  bool is_resting_() const {
    return this->resting_ && (this->awake_ || this->rest_duration_ != REST_AFTER_CLEANING_MS);
  }
  /// No automatic run for the duration. It can't cut a longer rest: no run starts during one.
  void start_rest_(uint32_t duration_ms, uint32_t now) {
    this->resting_ = true;
    this->rest_start_ = now;
    this->rest_duration_ = duration_ms;
  }
  void update_automatic_cleaning_(uint32_t now) {
    // cleared, not only compared: they would come back when the milliseconds wrap around
    if (this->prevented_ && now - this->prevented_start_ >= MAX_PREVENTED_MS)
      this->prevented_ = false;
    if (this->resting_ && now - this->rest_start_ >= this->rest_duration_)
      this->resting_ = false;
    if (!this->protection_.is_automatic())
      return;
    // all the time, so that it counts from the end of the run, whatever ends it
    this->start_rest_(REST_AFTER_CLEANING_MS, now);
    if (!this->is_automatic_cleaning_allowed_())
      this->protection_.stop();
  }
  bool is_value_over_(uint32_t now) const {
    const uint32_t elapsed = now - this->value_start_;
    if (this->value_ == Value::TEXT)
      return this->text_duration_ > 0 && elapsed >= this->text_duration_;
    const uint32_t duration = this->requested_ ? this->request_duration_ : this->extra_face_durations_[static_cast<uint8_t>(this->shown_face_)];
    return this->value_ != Value::NONE && elapsed >= this->animation_.get_duration(this->display_effect_) + duration;
  }
  Digits get_time_digits_(uint8_t hour, uint8_t minute, uint8_t second) const {
    if (this->twelve_hours_)
      hour = hour % 12 == 0 ? 12 : hour % 12;
    Digits digits = digit_pairs(hour, minute, second);
    const bool hide_zero = this->leading_zero_ == LeadingZero::AUTOMATIC ? this->twelve_hours_ : this->leading_zero_ == LeadingZero::HIDE;
    if (hide_zero && digits[0] == 0)
      digits[0] = BLANK;
    if (!this->show_seconds_)
      digits[4] = digits[5] = BLANK;
    return digits;
  }
  bool is_timer_shown_() const { return this->timer_active_ && this->value_ == Value::NONE; }
  /// All changes of the digits go through here: what show_next_() has prepared is void then.
  void show_(const Digits &digits, Effect effect, bool every_tube, uint32_t now, bool repeat = false) {
    this->ahead_ = this->format_effect_ = false;
    // something else comes
    if (every_tube)
      this->effect_over_time_ = Effect::NONE;
    this->animation_.show(digits, effect, every_tube, now, repeat);
  }
  /// The digit effect if it starts after the change of the second. If it would still run when the next one has to start, all
  /// later ones would be late as well: none then, so that the next one is in time.
  Effect get_late_effect_(const Digits &digits) const {
    // always starts with the change
    if (this->digit_effect_ == Effect::GLOW)
      return Effect::GLOW;
    const uint32_t duration = this->animation_.get_duration_to(digits, this->digit_effect_);
    return duration > 500 && duration <= 1000 ? Effect::NONE : this->digit_effect_;
  }
  void update_format_() {
    if (this->second_ == UNKNOWN)
      return;
    const Digits digits = this->get_time_digits_(this->moment_.hour, this->moment_.minute, this->moment_.second);
    this->format_changed_ = this->format_changed_ || digits != this->time_;
    this->time_ = digits;
  }
  /// Another format of the time comes with the whole digit effect. The next second waits for its end.
  void show_format_(uint32_t now) {
    if (this->animation_.is_running())
      return;
    this->format_effect_ = false;
    FacePicture face;
    if (this->format_changed_ && this->value_ == Value::NONE && !this->timer_active_ && !this->get_shown_face_(now, face)) {
      this->show_(this->time_, this->digit_effect_, false, now);
      this->format_effect_ = this->animation_.is_running();
    }
    this->format_changed_ = false;
  }
  /// What changes with the seconds: the timer, a face or the time
  void show_current_(uint32_t now) {
    FacePicture face;
    if (this->is_timer_shown_()) {
      const Digits digits = this->get_timer_digits_(now);
      this->show_(digits, this->get_late_effect_(digits), false, now);
    } else if (this->get_shown_face_(now, face)) {
      // a face doesn't interrupt an effect: some change faster than it ends
      if (!this->animation_.is_running()) {
        const Effect effect = face.steady ? this->digit_effect_ : this->get_late_effect_(face.digits);
        this->show_(face.digits, face.with_effect ? effect : Effect::NONE, false, now);
      }
    } else if (this->value_ == Value::NONE) {
      this->show_(this->time_, this->get_late_effect_(this->time_), false, now);
    }
  }
  /// The digits after the next change of the second, and when that is. Returns false if they are not known yet.
  bool get_next_(uint32_t now, Digits &next, uint32_t &change) const {
    if (this->is_timer_shown_()) {
      const uint32_t elapsed = now - this->timer_start_;
      if (this->timer_ended_ || elapsed >= this->timer_duration_)
        return false;
      change = now + 1000 - elapsed % 1000;
      next = this->get_timer_digits_(change);
      return true;
    }
    if (this->second_ == UNKNOWN || this->value_ == Value::TEXT)
      return false;
    const uint32_t second_of_day =
        (this->moment_.hour * 3600 + this->moment_.minute * 60 + this->moment_.second + 1) % 86400;
    const uint8_t hour = second_of_day / 3600, minute = second_of_day / 60 % 60, second = second_of_day % 60;
    // the effect of the whole display brings a value instead
    if (this->display_effect_ != Effect::NONE && this->is_value_next_(now))
      return false;
    change = this->second_start_ + 1000;
    FacePicture face;
    if (!this->get_shown_face_(now, face)) {
      next = this->get_time_digits_(hour, minute, second);
      return true;
    }
    const Moment moment{hour, minute, second, 0, this->moment_.timestamp + 1};
    if (!face.with_effect || face.steady)
      return false;
    // always there: a face with an effect doesn't end with the next second
    get_face(this->value_ == Value::FACE ? this->shown_face_ : this->face_, moment, this->countdown_target_,
             this->count_up_start_, face);
    next = face.digits;
    return true;
  }
  /// Starts the digit effect before the second changes, so that the new digits are there when it does and the dots light
  /// up. If that is not possible, show_current_() or set_time() starts it afterwards.
  void show_next_(uint32_t now) {
    Digits next;
    uint32_t change;
    // a digit that glows has to appear with the change
    if (this->digit_effect_ == Effect::GLOW || this->animation_.is_running() || !this->get_next_(now, next, change))
      return;
    const uint32_t duration = this->animation_.get_duration_to(next, this->digit_effect_);
    if (duration == 0 || duration > 1000)
      return;
    const uint32_t start = change - duration;
    // not from the middle of the effect if it was too early for it until now, e.g. after a value
    if (now - start >= MAX_EFFECT_DELAY_MS)
      return;
    this->show_(next, this->digit_effect_, false, start);
    this->ahead_ = true;
    this->ahead_start_ = start;
    this->ahead_duration_ = duration;
  }
  /// The time or the face instead of it, or the timer while it is active
  void show_time_again_(uint32_t now) {
    this->requested_ = false;
    this->value_ = Value::NONE;
    FacePicture face;
    this->show_(this->timer_active_                          ? this->get_timer_digits_(now)
                          : this->get_main_face_(now, face)         ? face.digits
                                                                       : this->time_,
                          this->display_effect_, true, now);
  }
  /// Returns false if there is nothing to show: most faces need the time
  bool get_face_(Face face, uint32_t now, FacePicture &out) const {
    if (face >= Face::DATE) {
      out = {};
      out.steady = true;
      return face == Face::DATE ? this->get_date_(out) : this->get_measured_(face, out.digits);
    }
    if (this->second_ == UNKNOWN)
      return false;
    Moment moment = this->moment_;
    moment.milliseconds = now - this->second_start_;
    moment.noise = this->noise_.get_digits();
    moment.number = this->number_;
    return get_face(face, moment, this->countdown_target_, this->count_up_start_, out);
  }
  /// The face that is there all the time. Without the time the tubes stay dark, also if it doesn't need it.
  bool get_main_face_(uint32_t now, FacePicture &out) const {
    return this->second_ != UNKNOWN && this->get_face_(this->face_, now, out);
  }
  bool get_date_(FacePicture &out) const {
    const bool month_first = this->date_format_ == DateFormat::MONTH_FIRST;
    out.digits = digit_pairs(month_first ? this->month_ : this->day_, month_first ? this->day_ : this->month_, this->year_);
    out.dots = {true, true};
    return this->day_ != 0;
  }
  /// What the sensor has measured. Returns false if it is unknown or can't be shown.
  bool get_measured_(Face face, Digits &out) const {
    const float value = face == Face::TEMPERATURE ? this->temperature_ : face == Face::PRESSURE ? this->pressure_ : this->humidity_;
    if (std::isnan(value))
      return false;
    if (face == Face::PRESSURE) {
      const float factor = this->pressure_unit_ == PressureUnit::MMHG   ? 0.750062f
                           : this->pressure_unit_ == PressureUnit::INHG ? 0.02953f
                                                                        : 1.0f;
      out = number_digits(std::lround(value * factor), 2);
      return true;
    }
    if (face == Face::HUMIDITY) {
      out = number_digits(std::lround(value), 2);
      return true;
    }
    const long temperature = std::lround(this->temperature_unit_ == TemperatureUnit::FAHRENHEIT ? value * 1.8f + 32 : value);
    if (temperature < 0)
      return false;
    // on the tubes 3 and 4, to tell it from the humidity
    const Digits right = number_digits(temperature, 2);
    out = {right[2], right[3], right[4], right[5], BLANK, BLANK};
    return true;
  }
  bool is_noise_shown_() const {
    if (this->second_ == UNKNOWN)
      return false;
    if (this->value_ == Value::FACE)
      return this->shown_face_ == Face::NOISE;
    return this->value_ == Value::NONE && !this->timer_active_ && this->face_ == Face::NOISE;
  }
  /// The face that is on the tubes now, all the time or among the values. Returns false if there is none.
  bool get_shown_face_(uint32_t now, FacePicture &out) const {
    if (this->value_ == Value::FACE)
      return this->get_face_(this->shown_face_, now, out);
    return this->value_ == Value::NONE && !this->timer_active_ && this->get_main_face_(now, out);
  }
  /// Rounded up: it starts with the whole duration, and ends when it reaches 0
  uint32_t get_timer_seconds_(uint32_t now) const {
    const uint32_t elapsed = now - this->timer_start_;
    return this->timer_ended_ || elapsed >= this->timer_duration_ ? 0 : (this->timer_duration_ - elapsed + 999) / 1000;
  }
  /// The dark half of the blinking zeros at the end of the timer
  bool is_blinked_off_(uint32_t now) const {
    return this->timer_ended_ && this->timer_active_ && this->timer_blink_ && this->value_ == Value::NONE &&
           (now - this->timer_start_) / BLINK_MS % 2 == 1;
  }
  Digits get_timer_digits_(uint32_t now) const {
    const uint32_t seconds = this->get_timer_seconds_(now);
    return digit_pairs(seconds / 3600, seconds / 60 % 60, seconds % 60);
  }
  /// How bright a dot looks, from 0 to 1
  float get_dot_light_(uint8_t dot, uint32_t now) const {
    if (this->value_ == Value::TEXT)
      return this->text_dots_[dot];
    FacePicture face;
    if (this->get_shown_face_(now, face)) {
      // the zeros at the end of the countdown blink together with their dots
      if (!this->face_dots_mode_ || face.blinking)
        return face.dots[dot];
      return this->get_mode_light_(*this->face_dots_mode_, dot, now);
    }
    // a face that has just lost what it shows
    if (this->value_ != Value::NONE)
      return 0.0f;
    if (this->timer_active_)
      return this->get_timer_seconds_(now) % 2 == 0 && !this->is_blinked_off_(now);
    if (dot == 1 && !this->show_seconds_)
      return 0.0f;
    return this->get_mode_light_(this->dots_mode_, dot, now);
  }
  /// Also in the wake-up and sleep animations
  float get_mode_light_(DotsMode mode, uint8_t dot, uint32_t now) const {
    if (mode == DotsMode::OFF)
      return 0.0f;
    // the pendulum goes on in the animations: it is never dark like the other modes
    if (mode != DotsMode::PENDULUM && this->get_switch_time_left_(now) > 0.0f)
      return this->switch_dots_light_;
    return this->get_blink_light_(mode, dot, now);
  }
  /// Always the same for a digit effect: with the digits that really change, some fades would be missing and others longer
  uint32_t get_dots_fade_duration_() const {
    const uint32_t effect_ms = this->animation_.get_new_digit_duration(this->digit_effect_);
    return std::max<uint32_t>((effect_ms > 0 ? effect_ms : DOTS_FADE_MS) * this->dots_fade_percent_ / 100, 1);
  }
  /// Only in PENDULUM it depends on the dot
  float get_blink_light_(DotsMode mode, uint8_t dot, uint32_t now) const {
    if (this->second_ == UNKNOWN || mode == DotsMode::OFF)
      return 0.0f;
    const bool blip = mode == DotsMode::BLIP;
    const bool pendulum = mode == DotsMode::PENDULUM;
    const uint32_t period = pendulum || mode == DotsMode::EVERY_2_SECONDS ? 2000 : 1000;
    // the even seconds, or the odd ones for the right dot of the pendulum
    const bool lit_second = period == 1000 || this->second_ % 2 == (pendulum ? dot : 0);
    const uint32_t lit = blip ? BLIP_MS : this->dots_duration_;
    if (mode == DotsMode::STEADY || lit >= period)
      return 1.0f;
    // the next second can come a bit late: no gap then
    const uint32_t elapsed = std::min<uint32_t>(now - this->second_start_, 999) + (lit_second ? 0 : 1000);
    const bool is_lit = elapsed < lit;
    // A fade is never longer than the dots are lit or dark. With both fades the shorter time counts for both: a light that gets bright
    // slower than dark looks wrong.
    const uint32_t dark = period - lit;
    const uint32_t room = blip ? dark : this->dots_fade_in_ && this->dots_fade_out_ ? std::min(lit, dark) : is_lit ? lit : dark;
    const float fade = std::min(this->get_dots_fade_duration_(), room);
    if (blip)
      return is_lit ? 1.0f : this->dots_fade_out_ ? std::max(1.0f - (elapsed - lit) / fade, 0.0f) : 0.0f;
    // The fades end with the switch, together with the digits. A value with its own dots can come with the next second: no fade
    // towards something that isn't shown then.
    const uint32_t left = (is_lit ? lit : period) - elapsed;
    const bool fades = is_lit ? this->dots_fade_out_ : this->dots_fade_in_;
    if (!fades || left >= fade || ((elapsed + left) % 1000 == 0 && this->is_value_next_(now)))
      return is_lit ? 1.0f : 0.0f;
    return is_lit ? left / fade : 1.0f - left / fade;
  }

  /// The next one that is switched on and has something to show, and isn't there all the time anyway. TIME if there is none.
  Face get_next_extra_face_(uint32_t now) const {
    FacePicture picture;
    for (uint8_t i = 1; i <= FACE_COUNT; i++) {
      const uint8_t next = (static_cast<uint8_t>(this->last_extra_face_) + i) % FACE_COUNT;
      const Face face = static_cast<Face>(next);
      if (this->extra_faces_[next] && face != this->face_ && this->get_face_(face, now, picture))
        return face;
    }
    return Face::TIME;
  }
  /// Whether the next second brings a value instead of the time or the face
  bool is_value_next_(uint32_t now) const {
    const uint8_t second = (this->moment_.second + 1) % 60, minute = (this->moment_.minute + (second == 0 ? 1 : 0)) % 60;
    return this->value_ == Value::NONE && display_effect_due(this->display_interval_, minute, second, this->display_second_) &&
           this->get_next_extra_face_(now) != Face::TIME;
  }
  /// Returns false if there is nothing to show.
  bool show_value_(Face face, uint32_t now) {
    FacePicture picture;
    if (!this->get_face_(face, now, picture))
      return false;
    this->value_ = Value::FACE;
    this->shown_face_ = face;
    this->value_start_ = now;
    this->show_(picture.digits, this->display_effect_, true, now);
    return true;
  }
  /// Shows the next value that was requested, or else the next face of this turn. Returns false if there is none.
  bool show_next_value_(uint32_t now) {
    if (this->requested_) {
      while (++this->request_position_ < this->request_.size) {
        if (this->show_value_(this->request_.faces[this->request_position_], now))
          return true;
      }
      return false;
    }
    // a text ends the turn
    if (this->value_ == Value::TEXT || this->turn_left_ == 0)
      return false;
    const Face face = this->get_next_extra_face_(now);
    if (face == Face::TIME || face == this->turn_first_)
      return false;
    if (this->turn_first_ == Face::TIME)
      this->turn_first_ = face;
    this->turn_left_--;
    this->last_extra_face_ = face;
    return this->show_value_(face, now);
  }
  SwitchAnimation get_switch_animation_() const { return this->awake_ ? this->wake_animation_ : this->sleep_animation_; }
  uint32_t get_switch_duration_() const {
    const SwitchAnimation animation = this->get_switch_animation_();
    // without an animation and a fade there is nothing to wait for
    if (animation == SwitchAnimation::NONE && !(this->awake_ ? this->wake_fade_ : this->sleep_fade_))
      return 0;
    return this->switch_speed_.to_real(switch_duration(animation));
  }
  /// The part of the running wake-up or sleep animation that is still to come, from 1 to 0. A state is there at once, without
  /// waking up.
  float get_switch_time_left_(uint32_t now) const {
    if (this->awake_ && this->is_status_shown_())
      return 0.0f;
    const uint32_t duration = this->get_switch_duration_(), elapsed = now - this->switch_start_;
    return this->switching_ && elapsed < duration ? static_cast<float>(duration - elapsed) / duration : 0.0f;
  }
  /// The time in the running wake-up animation, at normal speed. Falling asleep goes back to 0.
  uint32_t get_switch_position_(uint32_t now) const {
    const uint32_t elapsed = this->switch_speed_.to_normal(now - this->switch_start_);
    return this->awake_ ? elapsed : switch_duration(this->get_switch_animation_()) - elapsed;
  }
  /// The digits as the running wake-up or sleep animation shows them
  Digits get_switch_frame_(const Digits &digits, uint32_t now) const {
    if (this->get_switch_time_left_(now) <= 0.0f)
      return digits;
    return switch_frame(this->get_switch_animation_(), digits, this->get_switch_position_(now), this->switch_seed_);
  }
  /// The brightness of a digit or dot in the running animation, from 0 to 1. `start` is when it appears in it,
  /// `light` is a tube, or TUBE_COUNT + a dot.
  float get_appear_level_(uint32_t start, uint32_t light, uint32_t now) const {
    if (this->get_switch_time_left_(now) <= 0.0f)
      return 1.0f;
    return appear_level(this->get_switch_animation_(), start, this->get_switch_position_(now),
                        this->awake_ ? this->wake_digit_fade_ : this->sleep_digit_fade_,
                        light_seed(this->switch_seed_, light));
  }
  /// The lit time of the tubes without a fade, and how far the fade of the whole display is, from 0 to 1
  struct Light {
    uint16_t lit_us;
    float level;
  };
  Light get_light_(uint32_t now) const {
    if (this->awake_) {
      if (this->skip_fade_)
        return {this->target_lit_us_, 1.0f};
      return this->wake_up_fade_ ? Light{this->target_lit_us_, this->wake_up_level_} : Light{this->lit_us_, 1.0f};
    }
    const float left = this->get_switch_time_left_(now);
    if (left <= 0.0f)
      return {0, 0.0f};
    return {this->sleep_lit_us_, this->sleep_fade_ ? left / this->sleep_time_left_ : 1.0f};
  }
  uint16_t get_lit_time_(uint32_t now) const {
    const Light light = this->get_light_(now);
    return fade_lit_time(light.lit_us, light.level, this->fade_min_us_);
  }

  /// The values of the schedule, in their order
  /// How much more light a glowing digit gets than the others at first
  static constexpr float GLOW_GAIN = 2.0f;
  /// How long the dots are lit in BLIP, without the fade
  static constexpr uint32_t BLIP_MS = 100;
  /// How long the dots fade if the digits change at once
  static constexpr uint32_t DOTS_FADE_MS = 100;
  static constexpr uint8_t CALIBRATION_DIGIT = 8;
  /// The second as long as the time is not known
  static constexpr uint8_t UNKNOWN = 255;
  static constexpr uint32_t MAX_EFFECT_DELAY_MS = 100;
  /// 12 hours, like in the original firmware
  static constexpr int32_t MAX_PROTECTION_MINUTES = 720;
  static constexpr uint32_t AUTOMATIC_CLEANING_MS = 60000;
  static constexpr uint32_t MAX_PREVENTED_MS = 24 * 3600000;
  /// Home Assistant prevents the cleaning again meanwhile, if it has to. Clearly shorter than the 10 minutes after which the
  /// clock restarts without Wi-Fi, or it would never clean then.
  static constexpr uint32_t REST_AFTER_BOOT_MS = 5 * 60000;
  /// The time stays readable, also if many digits are neglected. Only while the tubes are on, see is_resting_().
  static constexpr uint32_t REST_AFTER_CLEANING_MS = 4 * 60000;
  static constexpr uint32_t REST_AFTER_STOP_MS = 3600000;
  /// Half of the period
  static constexpr uint32_t BLINK_MS = 500;
  /// With six digits
  static constexpr int32_t MAX_NUMBER = 999999;
  static constexpr uint32_t MAX_TIMER_S = 99 * 3600 + 59 * 60 + 59;

  Status status_;
  bool status_display_{false};
  Animation animation_;
  /// The effect of the whole display while the time or a face stays, see effect_over_picture()
  Effect effect_over_time_{Effect::NONE};
  uint32_t effect_over_time_start_{0};
  Ambient ambient_;
  Candles candles_;
  Geiger geiger_;
  RandomNumbers random_;
  NoiseDigits noise_;
  Protection protection_;
  bool automatic_cleaning_{false};
  float cleaning_threshold_{24.0f};
  float neglect_per_run_{6.0f};
  /// An automation has switched the automatic cleaning off for a while
  bool prevented_{false};
  uint32_t prevented_start_{0};
  /// The next automatic run has to wait, at first since the start of the clock
  bool resting_{true};
  uint32_t rest_start_{0};
  uint32_t rest_duration_{REST_AFTER_BOOT_MS};
  Effect digit_effect_{Effect::NONE};
  Effect display_effect_{Effect::NONE};
  uint8_t display_interval_{0};
  uint8_t display_second_{30};
  Digits time_{all_tubes(BLANK)};
  Value value_{Value::NONE};
  uint32_t value_start_{0};
  Face shown_face_{Face::TIME};
  uint32_t text_duration_{0};
  /// The value is one of `request_`, not of the schedule
  bool requested_{false};
  ValueList request_;
  uint8_t request_position_{0};
  uint32_t request_duration_{0};
  std::array<bool, DOT_COUNT> text_dots_{};
  bool twelve_hours_{false};
  LeadingZero leading_zero_{LeadingZero::AUTOMATIC};
  /// The digits of the time have another format now, but the tubes don't show it yet
  bool format_changed_{false};
  /// The digit effect for it is running
  bool format_effect_{false};
  bool timer_active_{false};
  /// It shows zeros. Then the start is the time when it ran out.
  bool timer_ended_{false};
  uint32_t timer_start_{0};
  uint32_t timer_duration_{0};
  uint32_t timer_end_ms_{30000};
  bool timer_blink_{true};
  DateFormat date_format_{DateFormat::DAY_FIRST};
  /// 0 as long as the date is not known
  uint8_t day_{0};
  uint8_t month_{0};
  uint8_t year_{0};
  TemperatureUnit temperature_unit_{TemperatureUnit::CELSIUS};
  float temperature_{NAN};
  PressureUnit pressure_unit_{PressureUnit::MBAR};
  float pressure_{NAN};
  float humidity_{NAN};
  uint16_t lit_us_{0};
  uint16_t target_lit_us_{0};
  uint16_t sleep_lit_us_{0};
  /// The part of the sleep animation that was still to come when it started
  float sleep_time_left_{1.0f};
  uint32_t switch_start_{0};
  bool switching_{false};
  /// The dots don't blink meanwhile
  float switch_dots_light_{0.0f};
  bool awake_{false};
  bool wake_fade_{true};
  bool sleep_fade_{true};
  Speed switch_speed_;
  bool wake_digit_fade_{false};
  bool sleep_digit_fade_{false};
  /// Until the light has reached the target
  bool skip_fade_{false};
  /// The light fades them in, also until it has reached the target
  bool wake_up_fade_{false};
  float wake_up_level_{0.0f};
  uint32_t switch_seed_{0};
  uint16_t fade_min_us_{MIN_FADE_US};
  SwitchAnimation wake_animation_{SwitchAnimation::ROLL};
  SwitchAnimation sleep_animation_{SwitchAnimation::ROLL};
  std::array<float, TUBE_COUNT> tube_scales_{1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
  float dots_scale_{1.0f};
  Moment moment_{};
  Face face_{Face::TIME};
  /// By their number
  std::array<bool, FACE_COUNT> extra_faces_{};
  std::array<uint32_t, FACE_COUNT> extra_face_durations_ = [] {
    std::array<uint32_t, FACE_COUNT> out{};
    for (uint8_t face = 0; face < FACE_COUNT; face++)
      out[face] = default_face_duration(face);
    return out;
  }();
  uint8_t faces_per_turn_{1};
  /// The date and the measured values come first
  Face last_extra_face_{Face::NUMBER};
  /// Of this turn: how many can still come, and the first one. TIME before it.
  uint8_t turn_left_{0};
  Face turn_first_{Face::TIME};
  uint32_t countdown_target_{0};
  uint32_t count_up_start_{0};
  ChosenNumber number_{};
  bool show_seconds_{true};
  DotsMode dots_mode_{DotsMode::EVERY_2_SECONDS};
  std::optional<DotsMode> face_dots_mode_;
  uint32_t dots_duration_{1000};
  bool dots_fade_in_{false};
  bool dots_fade_out_{false};
  uint16_t dots_fade_percent_{100};
  uint8_t second_{UNKNOWN};
  uint32_t second_start_{0};
  /// The digits are already the ones after the next change of the second. The effect for it ends with the change.
  bool ahead_{false};
  uint32_t ahead_start_{0};
  uint32_t ahead_duration_{0};
  bool calibrating_{false};
};

/// When the clock restarts because it lost a connection for too long. That can help if the network driver hangs. It waits
/// while the clock is busy, see is_busy().
class RestartTimeout {
 public:
  explicit RestartTimeout(uint32_t timeout_ms) : timeout_(timeout_ms) {}
  /// Call it all the time
  bool due(bool connected, bool busy, uint32_t now) {
    if (connected)
      this->last_connected_ = now;
    return !busy && now - this->last_connected_ >= this->timeout_;
  }

 protected:
  uint32_t timeout_;
  // or the start of the clock
  uint32_t last_connected_{0};
};

/// The PWM level of the buzzer for a volume in percent. The original firmware always uses 25 %, and we never go above it. The
/// volume is squared because the ear hears small levels better.
constexpr float buzzer_level(float volume) {
  const float share = std::clamp(volume / 100.0f, 0.0f, 1.0f);
  return 0.25f * share * share;
}

/// Once per hour, in its first minute.
class HourBeep {
 public:
  bool due(uint8_t hour, uint8_t minute) {
    // the clock has just started: it may have beeped before
    if (this->last_hour_ == UNKNOWN) {
      this->last_hour_ = hour;
      return false;
    }
    if (minute != 0 || hour == this->last_hour_)
      return false;
    this->last_hour_ = hour;
    return true;
  }

 protected:
  static constexpr uint8_t UNKNOWN = 255;
  uint8_t last_hour_{UNKNOWN};
};

}  // namespace esphome::nixie_tubes
