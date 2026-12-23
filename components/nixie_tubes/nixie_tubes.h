#pragma once

#include <array>
#include <atomic>
#include <vector>

#include <driver/gpio.h>
#include <driver/gptimer.h>

#include "esphome/core/component.h"
#include "esphome/core/helpers.h"
#include "esphome/core/preferences.h"
#include "clock_display.h"
#include "tube_wear.h"

namespace esphome::nixie_tubes {

/// Drives the six multiplexed tubes from a hardware timer, so that a busy main loop never leaves a tube lit.
class NixieTubes : public Component, public ClockDisplay {
 public:
  void set_pins(int data, int clock, int latch) {
    this->data_ = static_cast<gpio_num_t>(data);
    this->clock_ = static_cast<gpio_num_t>(clock);
    this->latch_ = static_cast<gpio_num_t>(latch);
  }
  void add_low_pin(int pin) { this->low_pins_.push_back(static_cast<gpio_num_t>(pin)); }

  void setup() override;
  void loop() override;
  void dump_config() override;
  // before anything else: the registers have a random state after power on
  float get_setup_priority() const override { return setup_priority::BUS + 100.0f; }
  // the registers keep their last state while the chip restarts
  void on_shutdown() override { this->stop(); }
  // on_shutdown() is too late: the preferences are written to the flash before it
  void on_safe_shutdown() override { this->save_wear_(); }

  const TubeWear &wear() const { return this->wear_; }

  /// Switches the tubes off until the next restart, before the flash is written: that can delay the timer.
  void stop();

 protected:
  static bool on_timer(gptimer_handle_t timer, const gptimer_alarm_event_data_t *event, void *param);
  esp_err_t start_timer_();
  void show_(uint16_t word);
  void save_wear_();

  gpio_num_t data_{GPIO_NUM_NC};
  gpio_num_t clock_{GPIO_NUM_NC};
  gpio_num_t latch_{GPIO_NUM_NC};
  std::vector<gpio_num_t> low_pins_;

  // written by the main loop, read by the timer
  std::array<std::atomic<uint8_t>, TUBE_COUNT> digits_{BLANK, BLANK, BLANK, BLANK, BLANK, BLANK};
  std::array<std::atomic<uint16_t>, TUBE_COUNT> lit_us_{};
  std::array<std::atomic<uint8_t>, TUBE_COUNT> old_digits_{BLANK, BLANK, BLANK, BLANK, BLANK, BLANK};
  std::array<std::atomic<uint16_t>, TUBE_COUNT> old_lit_us_{};
  std::atomic<uint8_t> only_tube_{TUBE_COUNT};
  std::atomic<bool> stopped_{false};
  // only used by the timer
  Multiplexer multiplexer_;

  HighFrequencyLoopRequester fast_loop_;
  TubeWear wear_;
  ESPPreferenceObject wear_storage_;
  uint8_t minutes_since_save_{0};
};

}  // namespace esphome::nixie_tubes
