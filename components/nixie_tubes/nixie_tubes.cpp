#include "nixie_tubes.h"

#include "esphome/core/log.h"

namespace esphome::nixie_tubes {

static const char *const TAG = "nixie_tubes";

static_assert(pdMS_TO_TICKS(1) == 1, "The multiplexing needs a tick of 1 ms");

static void init_output(gpio_num_t pin) {
  gpio_reset_pin(pin);
  gpio_set_level(pin, 0);
  gpio_set_direction(pin, GPIO_MODE_OUTPUT);
}

void NixieTubes::setup() {
  for (auto pin : {this->data_, this->clock_, this->latch_})
    init_output(pin);
  this->show_(0);
  for (auto pin : this->low_pins_)
    init_output(pin);

  // the highest priority, above the Wi-Fi: a delay is visible as flicker
  if (xTaskCreate(NixieTubes::task, "nixie_tubes", 2048, this, configMAX_PRIORITIES - 1, &this->task_) != pdPASS) {
    ESP_LOGE(TAG, "Could not start the task, the tubes stay off");
    this->mark_failed();
  }
}

void NixieTubes::dump_config() {
  ESP_LOGCONFIG(TAG, "Nixie tubes: data GPIO%d, clock GPIO%d, latch GPIO%d", this->data_, this->clock_, this->latch_);
  for (auto pin : this->low_pins_)
    ESP_LOGCONFIG(TAG, "  Kept low: GPIO%d", pin);
}

void NixieTubes::set_time(uint8_t hour, uint8_t minute, uint8_t second) {
  const uint8_t values[] = {hour, minute, second};
  for (uint8_t i = 0; i < 3; i++) {
    this->set_digit(i * 2, values[i] / 10);
    this->set_digit(i * 2 + 1, values[i] % 10);
  }
}

void NixieTubes::clear() {
  for (auto &digit : this->digits_)
    digit = BLANK;
}

void NixieTubes::stop() {
  this->stopped_ = true;
  // the task shows the dark state in its next slot
  vTaskDelay(pdMS_TO_TICKS(5));
}

void NixieTubes::show_(uint16_t word) {
  shift_out(word, [](int pin, bool level) { gpio_set_level(static_cast<gpio_num_t>(pin), level); }, this->data_,
            this->clock_, this->latch_);
}

void NixieTubes::task(void *param) {
  auto *tubes = static_cast<NixieTubes *>(param);
  Multiplexer multiplexer;
  std::array<uint8_t, TUBE_COUNT> digits{};
  TickType_t last_wake = xTaskGetTickCount();
  while (true) {
    for (uint8_t i = 0; i < TUBE_COUNT; i++)
      digits[i] = tubes->digits_[i];
    tubes->show_(multiplexer.next(digits, tubes->stopped_ ? Level::OFF : tubes->level_.load()));
    vTaskDelayUntil(&last_wake, 1);
  }
}

}  // namespace esphome::nixie_tubes
