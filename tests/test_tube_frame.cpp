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

std::vector<uint16_t> run(const std::array<uint8_t, TUBE_COUNT> &digits, Level level, int slots) {
  Registers registers;
  Multiplexer multiplexer;
  for (int i = 0; i < slots; i++)
    registers.show(multiplexer.next(digits, level));
  return registers.shown;
}

int main() {
  const std::array<uint8_t, TUBE_COUNT> digits{1, 2, 3, 4, 5, 9};
  const std::vector<uint16_t> frame{0x0402, 0x0804, 0x1008, 0x2010, 0x4020, 0x8200};

  // the words of the original firmware: digit | tube << 10
  CHECK(run(digits, Level::FULL, 6) == frame);

  // dimmed: two dark slots after each lit one
  auto dimmed = run(digits, Level::DIMMED, 18);
  for (int i = 0; i < 18; i++)
    CHECK(dimmed[i] == (i % 3 == 0 ? frame[i / 3] : 0));

  // off, and dark digits
  for (auto word : run(digits, Level::OFF, 20))
    CHECK(word == 0);
  CHECK(run({1, BLANK, 255, 4, 5, 6}, Level::FULL, 3) == (std::vector<uint16_t>{0x0402, 0, 0}));

  // whatever the input and however the level changes: never two tubes or two digits at once
  srand(1);
  Registers registers;
  Multiplexer multiplexer;
  for (int i = 0; i < 100000; i++) {
    std::array<uint8_t, TUBE_COUNT> random{};
    for (auto &digit : random)
      digit = rand() % 256;
    registers.show(multiplexer.next(random, static_cast<Level>(rand() % 3)));
    int digit_count = __builtin_popcount(registers.output & 0x03FF), tube_count = __builtin_popcount(registers.output >> 10);
    CHECK(digit_count == tube_count && tube_count <= 1);
  }
  printf("ok\n");
}
