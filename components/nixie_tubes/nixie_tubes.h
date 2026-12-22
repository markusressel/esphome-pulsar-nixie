#pragma once

#include <array>
#include <atomic>

#include <driver/gpio.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "esphome/core/component.h"
#include "tube_frame.h"

namespace esphome::nixie_tubes {

/// Drives the six multiplexed tubes from its own task, so that a busy main loop never leaves a tube lit.
class NixieTubes : public Component {
 public:
  void set_pins(int data, int clock, int latch) {
    this->data_ = static_cast<gpio_num_t>(data);
    this->clock_ = static_cast<gpio_num_t>(clock);
    this->latch_ = static_cast<gpio_num_t>(latch);
  }
  void add_low_pin(int pin) { this->low_pins_.push_back(static_cast<gpio_num_t>(pin)); }

  void setup() override;
  void dump_config() override;
  // before anything else: the registers have a random state after power on
  float get_setup_priority() const override { return setup_priority::BUS + 100.0f; }
  // the registers keep their last state while the chip restarts
  void on_shutdown() override { this->stop(); }

  void set_digit(uint8_t tube, uint8_t digit) {
    if (tube < TUBE_COUNT)
      this->digits_[tube] = digit;
  }
  void set_time(uint8_t hour, uint8_t minute, uint8_t second);
  void clear();

  void set_level(Level level) { this->level_ = level; }
  Level get_level() const { return this->level_; }

  /// Switches the tubes off until the next restart, before the flash is written: that can halt the task.
  void stop();

 protected:
  static void task(void *param);
  void show_(uint16_t word);

  gpio_num_t data_{GPIO_NUM_NC};
  gpio_num_t clock_{GPIO_NUM_NC};
  gpio_num_t latch_{GPIO_NUM_NC};
  std::vector<gpio_num_t> low_pins_;

  std::array<std::atomic<uint8_t>, TUBE_COUNT> digits_{BLANK, BLANK, BLANK, BLANK, BLANK, BLANK};
  std::atomic<Level> level_{Level::OFF};
  std::atomic<bool> stopped_{false};
  TaskHandle_t task_{nullptr};
};

}  // namespace esphome::nixie_tubes
