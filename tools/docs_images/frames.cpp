// Prints what the tubes show in each wake animation, for render.py: "<animation> <ms> <6 digits, 15 is dark> <level of each
// tube and dot, in 1/1000>"
#include <cstdio>

#include "effects.h"

using namespace esphome::nixie_tubes;

int main() {
  for (int i = 1; i <= static_cast<int>(SwitchAnimation::SLOT_MACHINE); i++) {
    const auto animation = static_cast<SwitchAnimation>(i);
    for (uint32_t t = 0; t <= switch_duration(animation); t += 10) {
      std::printf("%d %u", i, static_cast<unsigned>(t));
      for (const uint8_t digit : switch_frame(animation, {1, 2, 3, 4, 5, 6}, t))
        std::printf(" %d", digit <= 9 ? digit : 15);
      for (uint32_t tube = 0; tube < TUBE_COUNT; tube++)
        std::printf(" %.0f", 1000 * appear_level(animation, tube_start(animation, tube), t, true, light_seed(0, tube)));
      for (uint32_t dot = 0; dot < DOT_COUNT; dot++)
        std::printf(" %.0f", 1000 * appear_level(animation, dot_start(animation, dot), t, true, light_seed(0, TUBE_COUNT + dot)));
      std::printf("\n");
    }
  }
}
