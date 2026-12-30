#include "nixie_tubes.h"

#include <esp_attr.h>
#include <esp_random.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace esphome::nixie_tubes {

static const char *const TAG = "nixie_tubes";

static void init_output(gpio_num_t pin) {
  gpio_reset_pin(pin);
  gpio_set_level(pin, 0);
  gpio_set_direction(pin, GPIO_MODE_OUTPUT);
}

void NixieTubes::setup() {
  // thermal noise and the jitter of the clocks. Really random while the Wi-Fi is on.
  this->set_random_source(esp_random);
  for (auto pin : {this->data_, this->clock_, this->latch_})
    init_output(pin);
  this->show_(0);
  for (auto pin : this->low_pins_)
    init_output(pin);

  this->wear_storage_ = global_preferences->make_preference<WearState>(fnv1_hash("nixie_tubes_wear_1"), true);
  WearState wear;
  if (this->wear_storage_.load(&wear))
    this->wear_.set_state(wear);
  this->cleaning_wear_storage_ = global_preferences->make_preference<CleaningHours>(fnv1_hash("nixie_cleaning_wear_1"), true);
  CleaningHours cleaning_hours;
  if (this->cleaning_wear_storage_.load(&cleaning_hours))
    this->wear_.set_cleaning_state(cleaning_hours);
  this->digit_wear_storage_ = global_preferences->make_preference<DigitHours>(fnv1_hash("nixie_digit_wear_1"), true);
  DigitHours digit_hours;
  if (this->digit_wear_storage_.load(&digit_hours))
    this->wear_.set_digit_state(digit_hours);
  this->dot_wear_storage_ = global_preferences->make_preference<DotHours>(fnv1_hash("nixie_dots_wear_1"), true);
  DotHours dot_hours;
  if (this->dot_wear_storage_.load(&dot_hours))
    this->dot_wear_.set_state(dot_hours);

  const esp_err_t error = this->start_timer_();
  if (error != ESP_OK) {
    ESP_LOGE(TAG, "Could not start the timer, the tubes stay off: %s", esp_err_to_name(error));
    this->mark_failed();
  }
}

esp_err_t NixieTubes::start_timer_() {
  gptimer_config_t config = {};
  config.clk_src = GPTIMER_CLK_SRC_DEFAULT;
  config.direction = GPTIMER_COUNT_UP;
  config.resolution_hz = 1000000;  // 1 us
  gptimer_handle_t timer = nullptr;
  esp_err_t error = gptimer_new_timer(&config, &timer);
  if (error != ESP_OK)
    return error;
  gptimer_event_callbacks_t callbacks = {};
  callbacks.on_alarm = NixieTubes::on_timer;
  gptimer_alarm_config_t alarm = {};
  alarm.alarm_count = SLOT_US;
  if ((error = gptimer_register_event_callbacks(timer, &callbacks, this)) != ESP_OK ||
      (error = gptimer_set_alarm_action(timer, &alarm)) != ESP_OK || (error = gptimer_enable(timer)) != ESP_OK)
    return error;
  return gptimer_start(timer);
}

void NixieTubes::dump_config() {
  ESP_LOGCONFIG(TAG, "Nixie tubes: data GPIO%d, clock GPIO%d, latch GPIO%d", this->data_, this->clock_, this->latch_);
  for (auto pin : this->low_pins_)
    ESP_LOGCONFIG(TAG, "  Kept low: GPIO%d", pin);
}

void NixieTubes::loop() {
  const uint32_t now = millis();
  const Picture picture = this->get_picture(now);
  for (uint8_t i = 0; i < TUBE_COUNT; i++) {
    this->digits_[i] = picture.digits[i];
    this->lit_us_[i] = picture.lit_us[i];
    this->old_digits_[i] = picture.old_digits[i];
    this->old_lit_us_[i] = picture.old_lit_us[i];
  }
  this->only_tube_ = picture.only_tube;

  this->dot_wear_.update({this->get_dot_level(0, now), this->get_dot_level(1, now)}, now);
  if (this->wear_.update(picture, now)) {
    // every 15 minutes, to spare the flash
    if (++this->minutes_since_save_ >= 15)
      this->save_wear_();
    const TubeDigit worst = this->wear_.get_most_neglected();
    this->clean_if_neglected(worst.tube, worst.digit, this->wear_.get_neglect_hours(worst.tube, worst.digit), now);
  }

  // the steps of the effects are shorter than the normal interval of the main loop
  if (this->is_animating()) {
    this->fast_loop_.start();
  } else {
    this->fast_loop_.stop();
  }
}

void NixieTubes::stop() {
  this->stopped_ = true;
  // the timer shows the dark state in its next slot
  vTaskDelay(pdMS_TO_TICKS(5));
}

void NixieTubes::on_shutdown() {
  // the registers keep their last state while the chip restarts
  this->stop();
  this->save_wear_();
  // This runs after the other components, so ESPHome has already written the preferences. Not every restart calls
  // on_safe_shutdown(), which would be early enough.
  global_preferences->sync();
}

void NixieTubes::save_wear_() {
  this->minutes_since_save_ = 0;
  if (!this->wear_storage_.save(&this->wear_.get_state()))
    ESP_LOGW(TAG, "Could not save the wear of the tubes");
  if (!this->cleaning_wear_storage_.save(&this->wear_.get_cleaning_state()))
    ESP_LOGW(TAG, "Could not save the wear by the digit cleaning");
  if (!this->digit_wear_storage_.save(&this->wear_.get_digit_state()))
    ESP_LOGW(TAG, "Could not save the wear of the digits");
  if (!this->dot_wear_storage_.save(&this->dot_wear_.get_state()))
    ESP_LOGW(TAG, "Could not save the wear of the dots");
}

void IRAM_ATTR NixieTubes::show_(uint16_t word) {
  shift_out(word, [](int pin, bool level) { gpio_set_level(static_cast<gpio_num_t>(pin), level); }, this->data_,
            this->clock_, this->latch_);
}

// Runs in an interrupt: no logging, no blocking calls. It also runs while the flash is written, which switches the flash off
// (see __init__.py): everything it uses has to be in the RAM, or the clock crashes. `flatten` puts the functions of the headers
// into it. No tables and no switch with many cases in them: these end up in the flash.
__attribute__((flatten)) bool IRAM_ATTR NixieTubes::on_timer(gptimer_handle_t timer, const gptimer_alarm_event_data_t *event, void *param) {
  auto *tubes = static_cast<NixieTubes *>(param);
  Digits digits, old_digits;
  LitTimes lit_us, old_lit_us;
  for (uint8_t i = 0; i < TUBE_COUNT; i++) {
    digits[i] = tubes->digits_[i];
    lit_us[i] = tubes->lit_us_[i];
    old_digits[i] = tubes->old_digits_[i];
    old_lit_us[i] = tubes->old_lit_us_[i];
  }
  // stopped: dark at once, also in the middle of a slot
  const Step step = tubes->stopped_ ? Step{0, SLOT_US}
                                    : tubes->multiplexer_.next(digits, lit_us, tubes->only_tube_, old_digits, old_lit_us);
  tubes->show_(step.word);

  // from now on, not from the last alarm: a late interrupt must not shorten the next step or put its alarm in the past
  uint64_t now = event->count_value;
  gptimer_get_raw_count(timer, &now);
  gptimer_alarm_config_t alarm = {};
  alarm.alarm_count = now + step.duration_us;
  gptimer_set_alarm_action(timer, &alarm);
  return false;
}

}  // namespace esphome::nixie_tubes
