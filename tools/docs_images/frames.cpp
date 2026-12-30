// Prints what the tubes show, for render.py. First each wake animation: "<animation> <ms> <6 digits, 15 is dark> <level of each
// tube and dot, in 1/1000>". Then what the whole clock shows, for its states and effects: "<name> <ms> <digit, level, blended digit and its level of each tube> <level of each dot>"
#include <cmath>
#include <cstdio>

#include "clock_display.h"

using namespace esphome::nixie_tubes;

static int shown_digit(uint8_t digit) { return digit <= 9 ? digit : 15; }
/// How bright it looks, in 1/1000
static double level(float light) { return 1000 * std::sqrt(light); }

/// Plays the clock and prints the time from `from` to `to`. `update` does what the interval of clock.yaml does.
template<typename Update> static void print_scene(const char *name, ClockDisplay &display, uint32_t from, uint32_t to, Update update) {
  for (uint32_t t = 0; t <= to; t += 10) {
    update(t);
    const Picture picture = display.get_picture(t);
    if (t < from)
      continue;
    std::printf("%s %u", name, static_cast<unsigned>(t - from));
    for (uint8_t tube = 0; tube < TUBE_COUNT; tube++) {
      std::printf(" %d %.0f %d %.0f", shown_digit(picture.digits[tube]), level(picture.lit_us[tube] / 1000.0f),
                  shown_digit(picture.old_digits[tube]), level(picture.old_lit_us[tube] / 1000.0f));
    }
    std::printf(" %.0f %.0f\n", level(display.get_dot_level(0, t)), level(display.get_dot_level(1, t)));
  }
}

static void print_state(const char *name, const StatusInputs &inputs, bool time_known, uint32_t from, uint32_t to) {
  ClockDisplay display;
  // the defaults of clock.yaml
  display.set_status_display(true);
  display.set_wake_animation(SwitchAnimation::ONE_BY_ONE_FLIP);
  display.set_wake_digit_fade(true);
  display.set_digit_effect(Effect::FLIP_SEQUENCE);
  display.set_awake(true, 0);
  display.set_brightness(1.0f);
  print_scene(name, display, from, to, [&](uint32_t t) {
    if (time_known) {
      display.set_time(12, 34, 54 + t / 1000, t);
    } else {
      display.clear(t);
    }
    display.update_status(inputs, t);
  });
}

/// The running time, beginning with this one. A second before it isn't printed. `update` changes something meanwhile.
template<typename Update>
static void print_time(const char *name, ClockDisplay &display, float brightness, uint32_t second_of_day, uint32_t duration, Update update) {
  display.set_awake(true, 0U - 5000);
  display.get_picture(0U - 10);
  display.set_brightness(brightness);
  print_scene(name, display, 1000, 1000 + duration, [&](uint32_t t) {
    const uint32_t s = second_of_day - 1 + t / 1000;
    display.set_time(s / 3600, s / 60 % 60, s % 60, t);
    if (t >= 1000)
      update(t - 1000);
  });
}
static void print_time(const char *name, ClockDisplay &display, float brightness, uint32_t second_of_day, uint32_t duration) {
  print_time(name, display, brightness, second_of_day, duration, [](uint32_t) {});
}

static void print_digit_effect(const char *name, Effect effect) {
  ClockDisplay display;
  display.set_digit_effect(effect);
  // "Glow" needs room for more light. From 9:59:57 to 10:00:01.
  print_time(name, display, effect == Effect::GLOW ? 0.45f : 1.0f, 9 * 3600 + 59 * 60 + 57, 4000);
}

static void print_nixie_effect(const char *name, Effect effect) {
  ClockDisplay display;
  display.set_digit_effect(Effect::FLIP_SEQUENCE);
  display.set_display_effect(effect);
  // "Crossfade" needs something to blend into
  if (effect == Effect::CROSSFADE) {
    display.set_date(24, 12, 2026);
    display.set_date_format(DateFormat::DAY_FIRST);
  }
  // the effect comes at second 30
  print_time(name, display, 1.0f, 12 * 3600 + 34 * 60 + 29, 4000);
}

/// Much more often than on the clock: it plays every `interval` ms
static void print_ambient(const char *name, AmbientEffect effect, uint32_t interval, uint32_t duration,
                          WaveDirection direction = WaveDirection::LEFT_TO_RIGHT) {
  ClockDisplay display;
  display.set_digit_effect(Effect::FLIP_SEQUENCE);
  display.set_wave_direction(direction, 0);
  // with room for more light
  print_time(name, display, 0.35f, 12 * 3600 + 34 * 60 + 56, duration, [&](uint32_t t) {
    if (t % interval != 500)
      return;
    display.set_ambient(effect, false, 1000 + t);
    display.set_ambient(effect, true, 1000 + t);
  });
}

/// `begin` is when the picture starts: the random numbers are always the same, and something should happen in it
template<typename Switch> static void print_noise(const char *name, uint32_t begin, uint32_t duration, Switch switch_on) {
  ClockDisplay display;
  display.set_digit_effect(Effect::FLIP_SEQUENCE);
  switch_on(display);
  display.set_awake(true, 0U - 5000);
  display.get_picture(0U - 10);
  display.set_brightness(0.35f);
  print_scene(name, display, begin, begin + duration, [&](uint32_t t) {
    const uint32_t s = 12 * 3600 + 34 * 60 + t / 1000;
    display.set_time(s / 3600, s / 60 % 60, s % 60, t);
  });
}

int main() {
  for (int i = 1; i <= static_cast<int>(SwitchAnimation::FLIP_STAGGERED); i++) {
    const auto animation = static_cast<SwitchAnimation>(i);
    for (uint32_t t = 0; t <= switch_duration(animation); t += 10) {
      std::printf("%d %u", i, static_cast<unsigned>(t));
      for (const uint8_t digit : switch_frame(animation, {1, 2, 3, 4, 5, 6}, t))
        std::printf(" %d", shown_digit(digit));
      for (uint32_t tube = 0; tube < TUBE_COUNT; tube++)
        std::printf(" %.0f", 1000 * appear_level(animation, tube_start(animation, tube), t, true, light_seed(0, tube)));
      for (uint32_t dot = 0; dot < DOT_COUNT; dot++)
        std::printf(" %.0f", 1000 * appear_level(animation, dot_start(animation, dot), t, true, light_seed(0, TUBE_COUNT + dot)));
      std::printf("\n");
    }
  }
  const StatusInputs connected{.wifi = true, .address = 42};
  print_state("state-boot", {.wifi = true, .address = 42, .set_up = true, .power_on = true}, true, 0, 4000);
  // all digits once, after the first ones, so that the end fits the start
  print_state("state-connecting", {}, false, 12000, 24000);
  print_state("state-pending", connected, false, 0, 5000);

  print_digit_effect("digit-effect-flip-all", Effect::FLIP_ALL);
  print_digit_effect("digit-effect-flip-in-sequence", Effect::FLIP_SEQUENCE);
  print_digit_effect("digit-effect-flip-staggered", Effect::FLIP_STAGGERED);
  print_digit_effect("digit-effect-fade", Effect::FADE);
  print_digit_effect("digit-effect-crossfade", Effect::CROSSFADE);
  print_digit_effect("digit-effect-glow", Effect::GLOW);
  print_digit_effect("digit-effect-cathode-order", Effect::CATHODE_ORDER);
  print_digit_effect("digit-effect-odometer", Effect::ODOMETER);
  print_nixie_effect("nixie-effect-shift-left", Effect::SHIFT_LEFT);
  print_nixie_effect("nixie-effect-shift-right", Effect::SHIFT_RIGHT);
  print_nixie_effect("nixie-effect-flip-all", Effect::FLIP_ALL);
  print_nixie_effect("nixie-effect-flip-in-sequence", Effect::FLIP_SEQUENCE);
  print_nixie_effect("nixie-effect-flip-staggered", Effect::FLIP_STAGGERED);
  print_nixie_effect("nixie-effect-fade", Effect::FADE);
  print_nixie_effect("nixie-effect-crossfade", Effect::CROSSFADE);
  print_nixie_effect("nixie-effect-decode", Effect::DECODE);
  print_nixie_effect("nixie-effect-rubber-band", Effect::RUBBER_BAND);
  print_ambient("ambient-wave", AmbientEffect::WAVE, 4000, 4000);
  print_ambient("ambient-wave-from-center", AmbientEffect::WAVE, 4000, 4000, WaveDirection::FROM_CENTER);
  print_ambient("ambient-glints", AmbientEffect::GLINTS, 2000, 4000);
  print_ambient("ambient-glitch", AmbientEffect::GLITCH, 4000, 4000);
  print_noise("ambient-candle", 73000, 12000, [](ClockDisplay &display) { display.set_candles(true); });
  print_noise("ambient-geiger", 2000, 10000, [](ClockDisplay &display) {
    display.set_geiger(true);
    display.set_geiger_rate(60);
  });
  print_noise("clock-face-noise", 2000, 6000, [](ClockDisplay &display) { display.set_face(Face::NOISE, 0); });
  ClockDisplay display;
  display.set_dots_mode(DotsMode::PENDULUM);
  display.set_dots_fade_in(true);
  display.set_dots_fade_out(true);
  display.set_dots_fade_length(100);
  display.set_digit_effect(Effect::FLIP_SEQUENCE);
  print_time("dots-pendulum", display, 1.0f, 12 * 3600 + 34 * 60 + 56, 4000);
}
