// Runs the tube driver against simulated shift registers: just test
#include <cstdio>
#include <cstdlib>
#include <map>
#include <vector>

#include "../components/nixie_tubes/tube_frame.h"

using namespace esphome::nixie_tubes;

#define CHECK(condition) \
  do { \
    if (!(condition)) { \
      printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition); \
      exit(1); \
    } \
  } while (0)

constexpr int DATA = 0, CLOCK = 1, LATCH = 2;

/// Two 74HC595 in a row: shift on the rising clock edge, show on the rising latch edge.
struct Registers {
  std::map<int, bool> pins;
  uint16_t shift{0xFFFF};
  uint16_t output{0xFFFF};
  std::vector<uint16_t> shown;

  void set(int pin, bool level) {
    bool rising = level && !pins[pin];
    pins[pin] = level;
    if (rising && pin == CLOCK)
      shift = static_cast<uint16_t>(shift << 1 | (pins[DATA] ? 1 : 0));
    if (rising && pin == LATCH) {
      output = shift;
      shown.push_back(output);
    }
  }
  void show(uint16_t word) {
    shift_out(word, [this](int pin, bool level) { set(pin, level); }, DATA, CLOCK, LATCH);
  }
};

/// The shown words of the given number of steps, and how long each one was shown.
struct Run {
  std::vector<uint16_t> words, durations;
};

Run run(const std::array<uint8_t, TUBE_COUNT> &digits, uint16_t lit_us, int steps) {
  Registers registers;
  Multiplexer multiplexer;
  Run result;
  for (int i = 0; i < steps; i++) {
    const Step step = multiplexer.next(digits, lit_us);
    registers.show(step.word);
    result.durations.push_back(step.duration_us);
  }
  result.words = registers.shown;
  return result;
}

int main() {
  const std::array<uint8_t, TUBE_COUNT> digits{1, 2, 3, 4, 5, 9};
  const std::vector<uint16_t> frame{0x0402, 0x0804, 0x1008, 0x2010, 0x4020, 0x8200};

  // the words of the original firmware: digit | tube << 10, without a pause at full brightness
  CHECK(run(digits, SLOT_US, 6).words == frame);
  CHECK(run(digits, SLOT_US, 6).durations == std::vector<uint16_t>(6, SLOT_US));

  // dimmed: every slot is lit first and then dark, and always as long as a full one
  auto dimmed = run(digits, 300, 12);
  for (int i = 0; i < 12; i++) {
    CHECK(dimmed.words[i] == (i % 2 == 0 ? frame[i / 2] : 0));
    CHECK(dimmed.durations[i] == (i % 2 == 0 ? 300 : 700));
  }

  // off, and dark digits
  for (auto word : run(digits, 0, 20).words)
    CHECK(word == 0);
  CHECK(run({1, BLANK, 255, 4, 5, 6}, SLOT_US, 3).words == (std::vector<uint16_t>{0x0402, 0, 0}));

  // brightness: off, the shortest pulse, always rising, full. No dark time under 50 us.
  CHECK(lit_time(0.0f) == 0 && lit_time(-1.0f) == 0 && lit_time(__builtin_nanf("")) == 0);
  CHECK(lit_time(0.0001f) == MIN_LIT_US && lit_time(1.0f) == SLOT_US && lit_time(2.0f) == SLOT_US);
  for (int i = 1; i <= 1000; i++) {
    CHECK(lit_time(i / 1000.0f) >= lit_time((i - 1) / 1000.0f));
    CHECK(lit_time(i / 1000.0f) == SLOT_US || lit_time(i / 1000.0f) <= SLOT_US - 50);
  }

  // whatever the input and however the brightness changes: never two tubes or two digits at once
  srand(1);
  Registers registers;
  Multiplexer multiplexer;
  for (int i = 0; i < 100000; i++) {
    std::array<uint8_t, TUBE_COUNT> random{};
    for (auto &digit : random)
      digit = rand() % 256;
    const Step step = multiplexer.next(random, rand() % 1200);
    registers.show(step.word);
    CHECK(step.duration_us > 0 && step.duration_us <= SLOT_US);
    int digit_count = __builtin_popcount(registers.output & 0x03FF), tube_count = __builtin_popcount(registers.output >> 10);
    CHECK(digit_count == tube_count && tube_count <= 1);
  }
  printf("ok\n");
}
