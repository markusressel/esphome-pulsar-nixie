#pragma once

#include <array>
#include <atomic>
#include <vector>

#include <driver/gpio.h>
#include <driver/gptimer.h>

#include "esphome/core/component.h"
#include "tube_frame.h"

namespace esphome::nixie_tubes {

/// Drives the six multiplexed tubes from a hardware timer, so that a busy main loop never leaves a tube lit.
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

  /// From 0 (off) to 1
  void set_brightness(float brightness) { this->lit_us_ = lit_time(brightness); }
  /// The part of the time in which a tube is lit in its slot, from 0 to 1
  float get_duty() const { return static_cast<float>(this->lit_us_) / SLOT_US; }

  /// Switches the tubes off until the next restart, before the flash is written: that can delay the timer.
  void stop();

 protected:
  static bool on_timer(gptimer_handle_t timer, const gptimer_alarm_event_data_t *event, void *param);
  esp_err_t start_timer_();
  void show_(uint16_t word);

  gpio_num_t data_{GPIO_NUM_NC};
  gpio_num_t clock_{GPIO_NUM_NC};
  gpio_num_t latch_{GPIO_NUM_NC};
  std::vector<gpio_num_t> low_pins_;

  std::array<std::atomic<uint8_t>, TUBE_COUNT> digits_{BLANK, BLANK, BLANK, BLANK, BLANK, BLANK};
  std::atomic<uint16_t> lit_us_{0};
  std::atomic<bool> stopped_{false};
  // only used by the timer
  Multiplexer multiplexer_;
};

}  // namespace esphome::nixie_tubes
