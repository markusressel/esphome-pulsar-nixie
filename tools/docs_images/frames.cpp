// Prints what the tubes show, for render.py. First each wake animation: "<animation> <ms> <6 digits, 15 is dark> <level of each
// tube and dot, in 1/1000>". Then the states of the clock: "<name> <ms> <digit, level, blended digit and its level of each tube> <level of each dot>"
#include <cmath>
#include <cstdio>

#include "clock_display.h"

using namespace esphome::nixie_tubes;

static int shown_digit(uint8_t digit) { return digit <= 9 ? digit : 15; }
/// How bright it looks, in 1/1000
static double level(float light) { return 1000 * std::sqrt(light); }

/// Plays the clock from its start and prints the time from `from` to `to`
static void print_state(const char *name, const StatusInputs &inputs, bool time_known, uint32_t from, uint32_t to) {
  ClockDisplay display;
  // the defaults of clock.yaml
  display.set_status_display(true);
  display.set_wake_animation(SwitchAnimation::ONE_BY_ONE_FLIP);
  display.set_wake_digit_fade(true);
  display.set_digit_effect(Effect::FLIP_SEQUENCE);
  display.set_awake(true, 0);
  display.set_brightness(1.0f);
  for (uint32_t t = 0; t <= to; t += 10) {
    if (time_known) {
      display.set_time(12, 34, 54 + t / 1000, t);
    } else {
      display.clear(t);
    }
    display.update_status(inputs, t);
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

int main() {
  for (int i = 1; i <= static_cast<int>(SwitchAnimation::SLOT_MACHINE); i++) {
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
  print_state("boot", {.wifi = true, .address = 42, .set_up = true, .power_on = true}, true, 0, 4000);
  // all digits once, after the first ones, so that the end fits the start
  print_state("connecting", {}, false, 12000, 24000);
  print_state("pending", connected, false, 0, 5000);
}
