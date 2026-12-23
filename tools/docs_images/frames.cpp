// Prints what the tubes show in each wake animation, for render.py: "<animation> <ms> <6 digits, 15 is dark>"
#include <cstdio>

#include "effects.h"

using namespace esphome::nixie_tubes;

int main() {
  for (int i = 1; i <= static_cast<int>(SwitchAnimation::CENTER_FLIP); i++) {
    const auto animation = static_cast<SwitchAnimation>(i);
    for (uint32_t t = 0; t <= switch_duration(animation); t += 10) {
      std::printf("%d %u", i, static_cast<unsigned>(t));
      for (const uint8_t digit : switch_frame(animation, {1, 2, 3, 4, 5, 6}, t))
        std::printf(" %d", digit <= 9 ? digit : 15);
      std::printf("\n");
    }
  }
}
