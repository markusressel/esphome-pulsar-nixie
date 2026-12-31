#include <gtest/gtest.h>

#include <functional>
#include <vector>

#include "loop_clock.h"

using namespace esphome::nixie_tubes;

constexpr uint32_t SECOND = 1000;
constexpr uint32_t MINUTE = 60 * SECOND;
constexpr uint32_t HOUR = 60 * MINUTE;
constexpr uint32_t TICK = 20;
constexpr uint32_t PASS = 1200;
constexpr uint32_t BOOT = 1000;

/// The names in the messages of failed tests
void PrintTo(State state, std::ostream *out) {
  static const char *const NAMES[] = {"NONE", "BOOT", "CONNECTING", "WIFI_LOST", "PENDING"};
  *out << NAMES[static_cast<uint8_t>(state)];
}

/// What was on the tubes from when on, in ms since the start of the clock
struct Shown {
  uint32_t from;
  State state;
  bool operator==(const Shown &) const = default;
};
void PrintTo(const Shown &shown, std::ostream *out) {
  PrintTo(shown.state, out);
  *out << " from " << shown.from;
}
using Timeline = std::vector<Shown>;

/// The state, the display and the wear together, in the order of the real loop: every 20 ms the interval of clock.yaml, and
/// NixieTubes::loop() more often. Checks every picture.
class StatusClock {
 public:
  /// `second_of_day` is the time at the start
  explicit StatusClock(const StatusInputs &inputs, bool time_known = true, uint32_t second_of_day = 12 * 3600, uint32_t start = 0U - 5000)
      : inputs_(inputs), time_known_(time_known), second_of_day_(second_of_day), start_(start) {
    this->display_.set_status_display(true);
    this->display_.set_wake_animation(SwitchAnimation::ONE_BY_ONE_FLIP);
    this->display_.set_sleep_animation(SwitchAnimation::ONE_BY_ONE_FLIP);
    // the first update comes before the light
    this->interval_();
    this->loop_();
    this->switch_tubes(true);
  }

  uint32_t now() const { return this->start_ + this->elapsed_; }
  void switch_tubes(bool on) {
    this->display_.set_awake(on, this->now());
    this->display_.set_brightness(on ? 1.0f : 0.0f);
  }
  /// Until this time after the start
  void run_to(uint32_t elapsed) {
    while (this->elapsed_ < elapsed && !::testing::Test::HasFailure()) {
      this->elapsed_ += TICK / 2;
      if (this->elapsed_ % TICK == 0)
        this->interval_();
      this->loop_();
    }
  }
  void run(uint32_t duration) { this->run_to(this->elapsed_ + duration); }
  /// Returns whether the state came within the time
  bool run_to_state(State state, uint32_t limit) {
    for (const uint32_t start = this->elapsed_; this->display_.get_shown_state() != state; this->run(TICK / 2)) {
      if (this->elapsed_ - start >= limit || ::testing::Test::HasFailure())
        return false;
    }
    return true;
  }
  Digits get_time_digits() const {
    const uint32_t s = this->get_second_of_day_();
    return digit_pairs(s / 3600, s / 60 % 60, s % 60);
  }
  Digits get_digits() { return this->display_.get_picture(this->now()).digits; }

  ClockDisplay display_;
  TubeWear wear_;
  DotWear dot_wear_;
  StatusInputs inputs_;
  bool time_known_;
  Timeline timeline_;
  uint32_t elapsed_{0};
  /// The longest time without any light while a state was shown
  uint32_t longest_dark_{0};

 protected:
  uint32_t get_second_of_day_() const { return (this->second_of_day_ + this->elapsed_ / 1000) % 86400; }
  void interval_() {
    if (this->time_known_) {
      const uint32_t s = this->get_second_of_day_();
      this->display_.set_time(s / 3600, s / 60 % 60, s % 60, this->now(), 1798000000 + s);
    } else {
      this->display_.clear(this->now());
    }
    this->display_.update_timer(this->now());
    this->display_.update_status(this->inputs_, this->now());
    if (this->inputs_.wifi && this->inputs_.address != NO_ADDRESS)
      this->address_ = this->inputs_.address;
  }
  void loop_() {
    const Picture picture = this->display_.get_picture(this->now());
    this->dots_ = {this->display_.get_dot_level(0, this->now()), this->display_.get_dot_level(1, this->now())};
    this->dot_wear_.update(this->dots_, this->now());
    if (this->wear_.update(picture, this->now())) {
      const TubeDigit worst = this->wear_.get_most_neglected();
      this->display_.clean_if_neglected(worst.tube, worst.digit, this->wear_.get_neglect_hours(worst.tube, worst.digit), this->now());
    }
    const State state = this->display_.get_shown_state();
    if (this->timeline_.empty() || this->timeline_.back().state != state)
      this->timeline_.push_back({this->elapsed_, state});
    if (this->display_.is_lit(this->now()))
      this->check_(picture, state);
  }
  /// Whether the tubes and the dots show what the state says
  void check_(const Picture &picture, State state) {
    SCOPED_TRACE(::testing::Message() << this->elapsed_ << " ms, " << ::testing::PrintToString(state));
    uint32_t lit = 0, lit_us = 0;
    for (uint8_t tube = 0; tube < TUBE_COUNT; tube++) {
      const uint32_t tube_us = (picture.digits[tube] <= 9 ? picture.lit_us[tube] : 0) +
                               (picture.old_digits[tube] <= 9 ? picture.old_lit_us[tube] : 0);
      lit += tube_us > 0;
      lit_us += tube_us;
    }
    this->dark_ = lit_us > 0 || state == State::NONE ? 0 : this->dark_ + TICK / 2;
    this->longest_dark_ = std::max(this->longest_dark_, this->dark_);
    if (this->sleeping_)
      return;
    switch (state) {
      case State::BOOT:
        ASSERT_EQ(lit, 6);
        ASSERT_EQ(picture.digits, all_tubes(picture.digits[0]));
        ASSERT_EQ(this->dots_, (std::array<float, 2>{1.0f, 1.0f}));
        break;
      case State::CONNECTING:
      case State::WIFI_LOST:
        ASSERT_LE(lit, 2);
        ASSERT_EQ(this->dots_, (std::array<float, 2>{}));
        break;
      case State::PENDING:
        if (!this->display_.is_animating()) {
          ASSERT_EQ(picture.digits, number_digits(this->address_, 1));
        }
        ASSERT_EQ(this->dots_[0] + this->dots_[1], 1.0f);
        break;
      case State::NONE:
        break;
    }
  }

 public:
  /// The sleep animation runs over the picture
  bool sleeping_{false};

 protected:
  /// What PENDING is expected to show
  int16_t address_{NO_ADDRESS};
  uint32_t second_of_day_;
  uint32_t start_;
  uint32_t dark_{0};
  std::array<float, 2> dots_{};
};

constexpr StatusInputs NO_WIFI{};
constexpr StatusInputs WIFI{.wifi = true, .address = 42};
constexpr StatusInputs WITH_HOME_ASSISTANT{.wifi = true, .address = 42, .set_up = true};
constexpr StatusInputs power_on(StatusInputs inputs) {
  inputs.power_on = true;
  return inputs;
}

TEST(Status, PowerOnWithAKnownTimeAndWifiAfterASecond) {
  StatusInputs inputs = power_on(NO_WIFI);
  inputs.set_up = true;
  StatusClock clock(inputs);
  EXPECT_EQ(clock.get_digits(), all_tubes(0));
  clock.run_to(550);
  EXPECT_EQ(clock.get_digits(), all_tubes(5));
  clock.run_to(990);
  EXPECT_EQ(clock.get_digits(), all_tubes(9));
  clock.inputs_ = power_on(WITH_HOME_ASSISTANT);
  clock.run_to(BOOT);
  // comes in with the wake animation: the first tube flips, the others are dark
  EXPECT_TRUE(clock.display_.is_animating());
  EXPECT_EQ(clock.get_digits(), (Digits{0, BLANK, BLANK, BLANK, BLANK, BLANK}));
  clock.run_to(BOOT + 810);
  EXPECT_FALSE(clock.display_.is_animating());
  EXPECT_EQ(clock.get_digits(), clock.get_time_digits());
  clock.run_to(2 * HOUR);
  EXPECT_EQ(clock.timeline_, (Timeline{{0, State::BOOT}, {BOOT, State::NONE}}));
}

TEST(Status, PowerOnWithAKnownTimeAndWifiAfter20Seconds) {
  StatusInputs inputs = power_on(NO_WIFI);
  inputs.set_up = true;
  StatusClock clock(inputs);
  clock.run_to(20 * SECOND);
  clock.inputs_ = power_on(WITH_HOME_ASSISTANT);
  clock.run_to(HOUR);
  // to the end of the pass
  EXPECT_EQ(clock.timeline_, (Timeline{{0, State::BOOT}, {BOOT, State::CONNECTING}, {BOOT + 16 * PASS, State::NONE}}));
}

TEST(Status, ConnectingNeverOnlyFlashes) {
  StatusClock clock(power_on(NO_WIFI));
  clock.run_to(BOOT + TICK);
  clock.inputs_ = power_on(WITH_HOME_ASSISTANT);
  clock.run_to(MINUTE);
  EXPECT_EQ(clock.timeline_, (Timeline{{0, State::BOOT}, {BOOT, State::CONNECTING}, {BOOT + PASS, State::NONE}}));
}

TEST(Status, PowerOnWithAKnownTimeAndNoWifi) {
  // at 12:00:00, so that the times are easy to read
  StatusClock clock(power_on(NO_WIFI));
  clock.run_to(8 * MINUTE);
  Timeline expected{{0, State::BOOT}, {BOOT, State::CONNECTING}, {BOOT + 30 * SECOND, State::NONE}};
  // from 5 minutes on, at second 53
  for (const uint32_t minute : {5, 6, 7}) {
    const uint32_t start = minute * MINUTE + 53 * SECOND;
    expected.push_back({start, State::WIFI_LOST});
    expected.push_back({start + 2 * PASS, State::NONE});
  }
  EXPECT_EQ(clock.timeline_, expected);
}

TEST(Status, AShortWifiAtTheStartCounts) {
  // gone again before the end of BOOT
  StatusClock clock(power_on(WITH_HOME_ASSISTANT));
  clock.run_to(500);
  clock.inputs_ = power_on(NO_WIFI);
  clock.run_to(4 * MINUTE);
  EXPECT_EQ(clock.timeline_, (Timeline{{0, State::BOOT}, {BOOT, State::NONE}}));
}

TEST(Status, PowerOnWithoutATimeThenWifiThenHomeAssistant) {
  StatusClock clock(power_on(NO_WIFI), false);
  // much longer than with a known time
  clock.run_to(2 * MINUTE);
  clock.inputs_ = power_on(WIFI);
  clock.run_to(5 * MINUTE);
  clock.inputs_ = power_on(WITH_HOME_ASSISTANT);
  // connected, but the time comes a moment later
  clock.run(100);
  clock.time_known_ = true;
  clock.run(50);
  EXPECT_TRUE(clock.display_.is_animating());
  clock.run(850);
  EXPECT_EQ(clock.get_digits(), clock.get_time_digits());
  clock.run_to(2 * HOUR);
  EXPECT_EQ(clock.timeline_, (Timeline{{0, State::BOOT},
                                       {BOOT, State::CONNECTING},
                                       {BOOT + 100 * PASS, State::PENDING},
                                       {5 * MINUTE + 120, State::NONE}}));
  EXPECT_LE(clock.longest_dark_, TICK);
}

TEST(Status, TheTimeComesWhileItIsConnecting) {
  // no other source than Home Assistant is likely, but it must not hide the time any longer
  StatusClock clock(power_on(NO_WIFI), false);
  clock.run_to(BOOT + 100);
  clock.time_known_ = true;
  clock.run_to(MINUTE);
  EXPECT_EQ(clock.timeline_, (Timeline{{0, State::BOOT}, {BOOT, State::CONNECTING}, {BOOT + PASS, State::NONE}}));
}

TEST(Status, NoHintIfTheTimeComesAtSecond53) {
  for (const StatusInputs &inputs : {power_on(NO_WIFI), power_on(WIFI)}) {
    StatusClock clock(inputs, false);
    const State state = inputs.wifi ? State::PENDING : State::CONNECTING;
    clock.run_to(12 * MINUTE + 53 * SECOND + 500);
    ASSERT_EQ(clock.display_.get_shown_state(), state);
    clock.time_known_ = true;
    clock.run_to(13 * MINUTE);
    ASSERT_EQ(clock.timeline_.size(), 3);
    EXPECT_EQ(clock.timeline_[2].state, State::NONE);
  }
}

TEST(Status, TheTimeComesAndGoesInEveryState) {
  struct Case {
    State state;
    StatusInputs inputs;
    bool time_known;
    uint32_t start;
  };
  for (const Case &c : {Case{State::BOOT, power_on(NO_WIFI), true, 500}, Case{State::CONNECTING, power_on(NO_WIFI), true, 5000},
                        Case{State::WIFI_LOST, NO_WIFI, true, 5 * MINUTE + 54 * SECOND},
                        Case{State::PENDING, power_on(WIFI), true, 5 * MINUTE},
                        Case{State::PENDING, power_on(WIFI), true, 12 * MINUTE + 55 * SECOND},
                        Case{State::CONNECTING, NO_WIFI, false, 5000}, Case{State::PENDING, WIFI, false, 5000}}) {
    SCOPED_TRACE(::testing::PrintToString(c.state));
    StatusClock clock(c.inputs, c.time_known);
    clock.run_to(c.start);
    ASSERT_EQ(clock.display_.get_shown_state(), c.state);
    clock.time_known_ = !c.time_known;
    clock.run(3 * SECOND);
    clock.time_known_ = false;
    clock.run(3 * SECOND);
    EXPECT_EQ(clock.display_.get_shown_state(), c.inputs.wifi ? State::PENDING : State::CONNECTING);
    EXPECT_LE(clock.longest_dark_, TICK);
    clock.inputs_ = WITH_HOME_ASSISTANT;
    clock.time_known_ = true;
    clock.run(3 * SECOND);
    EXPECT_EQ(clock.display_.get_shown_state(), State::NONE);
    EXPECT_EQ(clock.get_digits(), clock.get_time_digits());
  }
}

TEST(Status, ARestartByItselfShowsAKnownTimeAtOnce) {
  for (const StatusInputs &inputs : {WITH_HOME_ASSISTANT, WIFI}) {
    StatusClock clock(inputs);
    clock.run_to(810);
    EXPECT_EQ(clock.get_digits(), clock.get_time_digits());
    // also without Home Assistant: it restarts every hour then
    clock.run_to(HOUR);
    EXPECT_EQ(clock.timeline_, (Timeline{{0, State::NONE}}));
  }
  StatusClock clock(NO_WIFI);
  clock.run_to(7 * MINUTE);
  EXPECT_EQ(clock.timeline_, (Timeline{{0, State::NONE},
                                       {5 * MINUTE + 53 * SECOND, State::WIFI_LOST},
                                       {5 * MINUTE + 53 * SECOND + 2 * PASS, State::NONE},
                                       {6 * MINUTE + 53 * SECOND, State::WIFI_LOST},
                                       {6 * MINUTE + 53 * SECOND + 2 * PASS, State::NONE}}));
}

TEST(Status, ARestartByItselfWithoutATimeIsNeverDark) {
  StatusClock clock(NO_WIFI, false);
  clock.run_to(12 * MINUTE);
  EXPECT_EQ(clock.timeline_, (Timeline{{0, State::CONNECTING}}));
  EXPECT_LE(clock.longest_dark_, TICK);

  // whoever is connected: the time is still missing
  StatusClock connected(WITH_HOME_ASSISTANT, false);
  connected.run_to(HOUR);
  EXPECT_EQ(connected.timeline_, (Timeline{{0, State::PENDING}}));
}

TEST(Status, ANewClockWithAKnownTimeForMoreThanAnHour) {
  StatusClock clock(power_on(WIFI));
  clock.run_to(3 * HOUR);
  constexpr uint32_t PENDING = 30 * SECOND;
  Timeline expected{{0, State::BOOT}, {BOOT, State::NONE}, {PENDING, State::PENDING}, {PENDING + 10 * MINUTE, State::NONE}};
  for (uint32_t minute = 10; minute < 60; minute++) {
    expected.push_back({minute * MINUTE + 53 * SECOND, State::PENDING});
    expected.push_back({minute * MINUTE + 58 * SECOND, State::NONE});
  }
  EXPECT_EQ(clock.timeline_, expected);
}

TEST(Status, PendingEndsWhenHomeAssistantConnects) {
  for (const uint32_t start : {5 * MINUTE, 12 * MINUTE + 55 * SECOND}) {  // permanent, and as a hint
    StatusClock clock(power_on(WIFI));
    clock.run_to(start);
    ASSERT_EQ(clock.display_.get_shown_state(), State::PENDING);
    clock.inputs_ = power_on(WITH_HOME_ASSISTANT);
    clock.run(TICK);
    EXPECT_EQ(clock.display_.get_shown_state(), State::NONE);
    clock.run(SECOND);
    EXPECT_EQ(clock.get_digits(), clock.get_time_digits());
    const size_t changes = clock.timeline_.size();
    clock.run_to(HOUR);
    EXPECT_EQ(clock.timeline_.size(), changes);
  }
}

TEST(Status, AClockThatWasSetUpBeforeTheUpdateGetsTimeToConnect) {
  // it has no mark yet
  StatusClock clock(power_on(WIFI));
  clock.run_to(29 * SECOND);
  clock.inputs_ = power_on(WITH_HOME_ASSISTANT);
  clock.run_to(2 * HOUR);
  EXPECT_EQ(clock.timeline_, (Timeline{{0, State::BOOT}, {BOOT, State::NONE}}));
}

TEST(Status, AFlappingWifi) {
  // without a time: the address stays while the Wi-Fi is gone for less than 10 s, also when the address comes back a bit later
  StatusClock clock(NO_WIFI, false);
  clock.run_to(PASS);
  for (int i = 0; i < 20; i++) {
    clock.inputs_ = StatusInputs{.wifi = true};
    clock.run(SECOND);
    clock.inputs_ = WIFI;
    clock.run(3 * SECOND);
    clock.inputs_ = NO_WIFI;
    clock.run(8 * SECOND);
  }
  ASSERT_EQ(clock.timeline_.size(), 2);
  EXPECT_EQ(clock.timeline_[1].state, State::PENDING);
  clock.run(2 * SECOND);
  EXPECT_EQ(clock.display_.get_shown_state(), State::CONNECTING);
  EXPECT_LE(clock.longest_dark_, TICK);

  // with a time: nothing at all
  StatusClock known(power_on(WITH_HOME_ASSISTANT));
  for (int i = 0; i < 100; i++) {
    known.inputs_.wifi = !known.inputs_.wifi;
    known.run(i % 7 * 10 * SECOND);
  }
  EXPECT_EQ(known.timeline_, (Timeline{{0, State::BOOT}, {BOOT, State::NONE}}));

  // PENDING with a known time doesn't jump either
  StatusClock pending(power_on(WIFI));
  pending.run_to(MINUTE);
  for (int i = 0; i < 40; i++) {
    pending.inputs_ = power_on(i % 2 == 0 ? NO_WIFI : WIFI);
    pending.run(9 * SECOND);
  }
  EXPECT_EQ(pending.timeline_, (Timeline{{0, State::BOOT}, {BOOT, State::NONE}, {30 * SECOND, State::PENDING}}));
}

TEST(Status, TheAddressNeverStartsWithoutTheWifi) {
  // the address is kept for 10 s without Wi-Fi, and its 30 s are over in between
  for (const uint32_t lost : {20100U, 21000U, 25000U, 29900U}) {
    SCOPED_TRACE(lost);
    StatusClock clock(power_on(WIFI));
    clock.run_to(lost);
    clock.inputs_ = power_on(NO_WIFI);
    EXPECT_FALSE(clock.run_to_state(State::PENDING, MINUTE));
    // with the Wi-Fi the 30 s start anew
    clock.inputs_ = power_on(WIFI);
    EXPECT_FALSE(clock.run_to_state(State::PENDING, 29 * SECOND));
    EXPECT_TRUE(clock.run_to_state(State::PENDING, 2 * SECOND));
  }
  // the same for a hint
  StatusClock clock(power_on(WIFI));
  clock.run_to(12 * MINUTE + 50 * SECOND);
  clock.inputs_ = power_on(NO_WIFI);
  EXPECT_FALSE(clock.run_to_state(State::PENDING, 30 * SECOND));
}

TEST(Status, TheWifiComesBackDuringAHint) {
  StatusClock clock(NO_WIFI);
  clock.run_to(5 * MINUTE + 54 * SECOND);
  clock.inputs_ = WITH_HOME_ASSISTANT;
  clock.run_to(HOUR);
  // to its end, and then no other one
  EXPECT_EQ(clock.timeline_, (Timeline{{0, State::NONE},
                                       {5 * MINUTE + 53 * SECOND, State::WIFI_LOST},
                                       {5 * MINUTE + 53 * SECOND + 2 * PASS, State::NONE}}));
}

TEST(Status, WithoutAnIpv4Address) {
  constexpr StatusInputs NO_IPV4{.wifi = true};
  StatusClock unknown(NO_IPV4, false);
  unknown.run_to(MINUTE);
  EXPECT_EQ(unknown.timeline_, (Timeline{{0, State::CONNECTING}}));
  // there is nothing to show instead of a known time
  StatusClock known(power_on(NO_IPV4));
  known.run_to(HOUR);
  EXPECT_EQ(known.timeline_, (Timeline{{0, State::BOOT}, {BOOT, State::NONE}}));
}

TEST(Status, TheWander) {
  StatusClock clock(NO_WIFI, false);
  std::vector<std::pair<uint8_t, uint8_t>> steps;  // tube and digit
  // in the second half of a step, only one tube is lit
  for (uint32_t t = 150; t < 11 * PASS; t += 200) {
    clock.run_to(t);
    const Picture picture = clock.display_.get_picture(clock.now());
    for (uint8_t tube = 0; tube < TUBE_COUNT; tube++) {
      if (picture.digits[tube] <= 9)
        steps.push_back({tube, picture.digits[tube]});
    }
  }
  ASSERT_EQ(steps.size(), 66);
  for (uint32_t i = 0; i < steps.size(); i++) {
    const uint8_t pass = i / 6, step = i % 6;
    EXPECT_EQ(steps[i].first, pass % 2 == 0 ? step : 5 - step) << i;
    EXPECT_EQ(steps[i].second, pass % 10) << i;
  }
}

TEST(Status, TheWanderBlends) {
  StatusClock clock(NO_WIFI, false);
  // from the first tube to the second one
  clock.run_to(250);
  Picture picture = clock.display_.get_picture(clock.now());
  EXPECT_EQ(picture.digits, (Digits{0, 0, BLANK, BLANK, BLANK, BLANK}));
  EXPECT_EQ(picture.lit_us[0], 344);
  EXPECT_EQ(picture.lit_us[1], 344);
  // the same tube with the next digit when it turns
  clock.run_to(PASS + 50);
  picture = clock.display_.get_picture(clock.now());
  EXPECT_EQ(picture.digits, (Digits{BLANK, BLANK, BLANK, BLANK, BLANK, 1}));
  EXPECT_EQ(picture.old_digits, (Digits{BLANK, BLANK, BLANK, BLANK, BLANK, 0}));
  EXPECT_EQ(picture.lit_us[5], 500);
  EXPECT_EQ(picture.old_lit_us[5], 500);
  // on the way back
  clock.run_to(PASS + 250);
  EXPECT_EQ(clock.get_digits(), (Digits{BLANK, BLANK, BLANK, BLANK, 1, 1}));
}

TEST(Status, TheAddressSlidesIn) {
  StatusClock clock(WIFI, false);
  // at once, without the dark time of the tubes before it
  EXPECT_EQ(clock.get_digits(), (Digits{BLANK, BLANK, BLANK, BLANK, BLANK, 4}));
  EXPECT_TRUE(clock.display_.is_animating());
  clock.run_to(200);
  EXPECT_EQ(clock.get_digits(), (Digits{BLANK, BLANK, BLANK, BLANK, 4, 2}));
  clock.run_to(320);
  EXPECT_FALSE(clock.display_.is_animating());
  // the dots take turns
  EXPECT_EQ(clock.display_.get_dot_level(0, clock.now()), 1.0f);
  EXPECT_EQ(clock.display_.get_dot_level(1, clock.now()), 0.0f);
  clock.run_to(520);
  EXPECT_EQ(clock.display_.get_dot_level(0, clock.now()), 0.0f);
  EXPECT_EQ(clock.display_.get_dot_level(1, clock.now()), 1.0f);

  // every number of digits
  for (const int16_t address : {0, 7, 10, 99, 100, 255}) {
    clock.inputs_.address = address;
    clock.run(SECOND);
    EXPECT_EQ(clock.get_digits(), number_digits(address, 1));
  }
}

TEST(Status, SwitchedOffAndOnInEveryState) {
  struct Case {
    State state;
    StatusInputs inputs;
    bool time_known;
    uint32_t start;
  };
  for (const Case &c : {Case{State::BOOT, power_on(NO_WIFI), true, 300}, Case{State::CONNECTING, power_on(NO_WIFI), true, 5000},
                        Case{State::CONNECTING, NO_WIFI, false, 5000}, Case{State::PENDING, WIFI, false, 5000},
                        Case{State::PENDING, power_on(WIFI), true, 5 * MINUTE},
                        Case{State::PENDING, power_on(WIFI), true, 12 * MINUTE + 53500},
                        Case{State::WIFI_LOST, NO_WIFI, true, 5 * MINUTE + 53500}}) {
    // from the full brightness, turned around in the middle of the sleep animation, and after its end
    for (const uint32_t off : {400, 2000}) {
      SCOPED_TRACE(::testing::Message() << ::testing::PrintToString(c.state) << " " << off);
      StatusClock clock(c.inputs, c.time_known);
      clock.run_to(c.start);
      ASSERT_EQ(clock.display_.get_shown_state(), c.state);
      clock.sleeping_ = true;
      clock.switch_tubes(false);
      // the sleep animation runs over it, from its start
      clock.run(10);
      EXPECT_TRUE(clock.display_.is_lit(clock.now()));
      EXPECT_TRUE(clock.display_.is_animating());
      clock.run(off - 10);
      if (off == 2000) {
        EXPECT_FALSE(clock.display_.is_lit(clock.now()));
        EXPECT_FALSE(clock.display_.is_animating());
        EXPECT_EQ(clock.display_.get_dot_level(0, clock.now()) + clock.display_.get_dot_level(1, clock.now()), 0.0f);
      }
      clock.sleeping_ = false;
      clock.longest_dark_ = 0;
      clock.switch_tubes(true);
      clock.run(10);
      const State state = clock.display_.get_shown_state();
      // checks the picture without a wake animation
      clock.run(150);
      if (state != State::NONE) {
        EXPECT_LE(clock.longest_dark_, TICK);
      }
      clock.run(5 * SECOND);
      if (clock.display_.get_shown_state() == State::NONE) {
        EXPECT_EQ(clock.get_digits(), clock.get_time_digits());
      }
      if (!c.time_known) {
        EXPECT_EQ(state, c.state);
      }
    }
  }
}

TEST(Status, TheFadeOfTheLightRunsOverAState) {
  StatusClock clock(NO_WIFI, false);
  clock.run_to(5 * SECOND);
  clock.sleeping_ = true;
  clock.switch_tubes(false);
  clock.run(2 * SECOND);
  clock.display_.set_awake(true, clock.now());
  clock.display_.set_brightness(0.25f, 1.0f);
  const Picture picture = clock.display_.get_picture(clock.now());
  EXPECT_LE(*std::max_element(picture.lit_us.begin(), picture.lit_us.end()), 344);
  EXPECT_TRUE(clock.display_.is_lit(clock.now()));
}

TEST(Status, NothingStartsWhenAStateEndsWhileTheTubesAreOff) {
  StatusClock clock(power_on(WIFI));
  clock.run_to(MINUTE);
  clock.sleeping_ = true;
  clock.switch_tubes(false);
  clock.run(2 * SECOND);
  clock.inputs_ = power_on(WITH_HOME_ASSISTANT);
  clock.run(SECOND);
  EXPECT_FALSE(clock.display_.is_animating());
  EXPECT_FALSE(clock.display_.is_lit(clock.now()));
}

TEST(Status, TheNextChangeOfTheBrightnessDoesNotJump) {
  StatusClock clock(power_on(WITH_HOME_ASSISTANT));
  // the time has just started to come in
  clock.run_to(BOOT + 50);
  clock.display_.set_brightness(0.5f, 0.2f);
  EXPECT_EQ(clock.display_.get_picture(clock.now()).lit_us[0], lit_time(0.5f));
}

TEST(Status, TheTimeComesInWithTheWakeAnimation) {
  for (int i = 0; i < SWITCH_ANIMATION_COUNT; i++) {
    SCOPED_TRACE(i);
    StatusClock clock(power_on(WITH_HOME_ASSISTANT));
    clock.display_.set_wake_animation(static_cast<SwitchAnimation>(i));
    clock.run_to(BOOT);
    EXPECT_EQ(clock.display_.is_animating(), i > 0);
    clock.run(100);
    // the dots take part in it, and don't blink meanwhile
    clock.display_.set_dots_mode(DotsMode::OFF);
    clock.run(switch_duration(static_cast<SwitchAnimation>(i)) - 100);
    EXPECT_FALSE(clock.display_.is_animating());
    EXPECT_EQ(clock.get_digits(), clock.get_time_digits());
  }
}

TEST(Status, TheTimeComesInWithoutDotsThatAreOff) {
  StatusClock clock(power_on(WITH_HOME_ASSISTANT));
  clock.display_.set_wake_animation(SwitchAnimation::ONE_BY_ONE);
  clock.display_.set_dots_mode(DotsMode::OFF);
  clock.run_to(BOOT);
  EXPECT_TRUE(clock.display_.is_animating());
  for (uint32_t t = 0; t < 2 * SECOND; t += 100) {
    clock.run(100);
    EXPECT_EQ(clock.display_.get_dot_level(0, clock.now()) + clock.display_.get_dot_level(1, clock.now()), 0.0f) << t;
  }
}

/// Everything that somebody can start over a state, and automatic cleaning
struct Action {
  const char *name;
  std::function<void(ClockDisplay &, uint32_t)> start;
  std::function<void(ClockDisplay &, uint32_t)> stop;
  bool (*is_shown)(const Picture &);
};
const Action ACTIONS[] = {
    {"timer", [](ClockDisplay &d, uint32_t now) { d.start_timer(600, now); }, [](ClockDisplay &d, uint32_t now) { d.stop_timer(now); },
     [](const Picture &p) { return p.digits[0] == 0 && p.digits[1] == 0 && (p.digits[2] == 1 || p.digits[3] == 9); }},
    {"text", [](ClockDisplay &d, uint32_t now) { d.show_text("987654", 0, now); },
     [](ClockDisplay &d, uint32_t now) { d.show_text("", 0, now); }, [](const Picture &p) { return p.digits == Digits{9, 8, 7, 6, 5, 4}; }},
    {"text with an end", [](ClockDisplay &d, uint32_t now) { d.show_text("987654", 500, now); }, [](ClockDisplay &, uint32_t) {},
     [](const Picture &p) { return p.digits == Digits{9, 8, 7, 6, 5, 4}; }},
    {"values", [](ClockDisplay &d, uint32_t now) { d.show_values("humidity", MINUTE, now); },
     [](ClockDisplay &d, uint32_t now) { d.show_values("", 0, now); },
     [](const Picture &p) { return p.digits == number_digits(34, 2); }},
    {"cleaning by hand", [](ClockDisplay &d, uint32_t now) { d.start_protection(2, 7, MINUTE, now); },
     [](ClockDisplay &d, uint32_t now) { d.stop_protection(now); },
     [](const Picture &p) { return p.cleaning && p.only_tube == 2; }},
    {"automatic cleaning",
     [](ClockDisplay &d, uint32_t now) {
       d.set_automatic_cleaning(true);
       d.set_awake(false, now);  // no rest
       d.clean_if_neglected(3, 7, 200, now);
       d.set_awake(true, now);
     },
     [](ClockDisplay &d, uint32_t) { d.set_automatic_cleaning(false); }, [](const Picture &p) { return p.cleaning && p.only_tube == 3; }},
    {"calibration", [](ClockDisplay &d, uint32_t) { d.set_calibrating(true); }, [](ClockDisplay &d, uint32_t) { d.set_calibrating(false); },
     [](const Picture &p) { return p.digits == all_tubes(8); }},
};

struct StateCase {
  State state;
  StatusInputs inputs;
  bool time_known;
  uint32_t start;
  State after;
};
class StatusOverridden : public ::testing::TestWithParam<StateCase> {};
INSTANTIATE_TEST_SUITE_P(
    All, StatusOverridden,
    ::testing::Values(StateCase{State::BOOT, power_on(NO_WIFI), true, 300, State::CONNECTING},
                      StateCase{State::CONNECTING, power_on(NO_WIFI), true, 5000, State::CONNECTING},
                      StateCase{State::CONNECTING, NO_WIFI, false, 6 * MINUTE, State::CONNECTING},
                      StateCase{State::PENDING, WIFI, false, 6 * MINUTE, State::PENDING},
                      StateCase{State::PENDING, power_on(WIFI), true, 6 * MINUTE, State::PENDING},
                      // a hint is over then, and the next one comes in the next minute
                      StateCase{State::PENDING, power_on(WIFI), true, 12 * MINUTE + 53500, State::NONE},
                      StateCase{State::WIFI_LOST, NO_WIFI, true, 5 * MINUTE + 53500, State::NONE}),
    [](const auto &info) { return std::to_string(info.index); });

TEST_P(StatusOverridden, ByWhatSomebodyStarts) {
  const StateCase &c = GetParam();
  for (const Action &action : ACTIONS) {
    if (std::string_view(action.name) == "automatic cleaning" && c.start < 5 * MINUTE)
      continue;  // it rests after the start
    SCOPED_TRACE(::testing::Message() << ::testing::PrintToString(c.state) << ", " << action.name);
    StatusClock clock(c.inputs, c.time_known);
    clock.display_.set_humidity(34.0f);
    clock.run_to(c.start);
    ASSERT_EQ(clock.display_.get_shown_state(), c.state);
    action.start(clock.display_, clock.now());
    // at once, not with the next update
    EXPECT_TRUE(action.is_shown(clock.display_.get_picture(clock.now())));
    EXPECT_EQ(clock.display_.get_shown_state(), State::NONE);
    clock.run(490);
    EXPECT_TRUE(action.is_shown(clock.display_.get_picture(clock.now())));
    action.stop(clock.display_, clock.now());
    clock.run(800);
    EXPECT_EQ(clock.display_.get_shown_state(), c.after);
    if (c.after == State::NONE) {
      EXPECT_EQ(clock.get_digits(), clock.get_time_digits());
    }
    EXPECT_LE(clock.longest_dark_, TICK);
  }
}

TEST(Status, NoOtherEffectShowsThroughAState) {
  for (const StatusInputs &inputs : {power_on(WIFI), power_on(NO_WIFI)}) {
    StatusClock clock(inputs);
    clock.display_.set_digit_effect(Effect::CATHODE_ORDER);
    clock.display_.set_display_effect(Effect::DECODE);
    clock.display_.set_display_interval(0);
    clock.display_.set_dots_mode(DotsMode::PENDULUM);
    // the pictures and the dots are checked while it runs
    for (uint32_t t = 0; t < 90 * SECOND; t += 200) {
      for (const AmbientEffect effect : {AmbientEffect::WAVE, AmbientEffect::GLINTS, AmbientEffect::GLITCH}) {
        clock.display_.set_ambient(effect, false, clock.now());
        clock.display_.set_ambient(effect, clock.display_.get_shown_state() != State::NONE, clock.now());
      }
      clock.run(200);
    }
    EXPECT_LE(clock.longest_dark_, TICK);
    // the times of the states are the same
    const State first = inputs.wifi ? State::PENDING : State::CONNECTING;
    ASSERT_GE(clock.timeline_.size(), 3);
    EXPECT_TRUE(std::count_if(clock.timeline_.begin(), clock.timeline_.end(), [&](const Shown &shown) { return shown.state == first; }) == 1);
  }
}

TEST(Status, AStateThatEndsUnderATextStartsNothing) {
  StatusClock clock(power_on(WIFI));
  clock.run_to(MINUTE);
  clock.display_.show_text("987654", 0, clock.now());
  clock.run(SECOND);
  clock.inputs_ = power_on(WITH_HOME_ASSISTANT);
  clock.run(SECOND);
  EXPECT_EQ(clock.get_digits(), (Digits{9, 8, 7, 6, 5, 4}));
  EXPECT_FALSE(clock.display_.is_animating());
  clock.display_.show_text("", 0, clock.now());
  clock.run(TICK);
  EXPECT_FALSE(clock.display_.is_animating());
  EXPECT_EQ(clock.get_digits(), clock.get_time_digits());
}

TEST(Status, AHintIsLeftOutIfSomethingElseIsOnTheTubes) {
  struct Case {
    const char *name;
    uint32_t second;  // when it starts. The hint would come at 53.
    void (*start)(ClockDisplay &, uint32_t now);
  };
  const Case cases[] = {
      {"text", 52, [](ClockDisplay &d, uint32_t now) { d.show_text("42", 2000, now); }},
      {"calibration", 52, [](ClockDisplay &d, uint32_t) { d.set_calibrating(true); }},
      {"tubes off", 40, [](ClockDisplay &d, uint32_t now) { d.set_awake(false, now); }},
      {"wake animation", 52,
       [](ClockDisplay &d, uint32_t now) {
         d.set_switch_speed(25);
         d.set_awake(false, now - 10000);
         d.get_picture(now);
         d.set_awake(true, now);
       }},
      // these are only possible with an effect that is much slower than the settings allow
      {"value", 29,
       [](ClockDisplay &d, uint32_t) {
         d.set_display_interval(0);
         d.set_extra_face(Face::BINARY, true);
         d.set_display_effect(Effect::FLIP_ALL);
         d.set_effect_speed(2);
       }},
      {"effect of the whole display", 50,
       [](ClockDisplay &d, uint32_t now) {
         d.set_display_effect(Effect::FLIP_ALL);
         d.set_effect_speed(10);
         d.set_face(Face::UNIX, now);
       }},
      {"effect over the time", 29,
       [](ClockDisplay &d, uint32_t) {
         d.set_display_interval(0);
         d.set_digit_effect(Effect::FLIP_SEQUENCE);
         d.set_display_effect(Effect::FLIP_ALL);
         d.set_effect_speed(2);
       }},
  };
  for (const Case &c : cases) {
    SCOPED_TRACE(c.name);
    StatusClock clock(NO_WIFI);
    clock.sleeping_ = true;
    clock.run_to(5 * MINUTE + c.second * SECOND + 500);
    c.start(clock.display_, clock.now());
    clock.run_to(5 * MINUTE + 59 * SECOND);
    EXPECT_EQ(clock.timeline_, (Timeline{{0, State::NONE}}));
  }
}

/// The parameters: the option of "Show Every" and the nixie effect
class StatusSchedule : public ::testing::TestWithParam<std::tuple<int, Effect>> {};
static std::string schedule_name(const ::testing::TestParamInfo<std::tuple<int, Effect>> &info) {
  return std::to_string(std::get<0>(info.param)) + "_" + std::to_string(static_cast<int>(std::get<1>(info.param)));
}
INSTANTIATE_TEST_SUITE_P(All, StatusSchedule, ::testing::Combine(::testing::Range(0, 7), ::testing::Values(Effect::NONE, Effect::FLIP_SEQUENCE)),
                         schedule_name);
INSTANTIATE_TEST_SUITE_P(Longest, StatusSchedule, ::testing::Combine(::testing::Range(0, 2), ::testing::Values(Effect::DECODE)), schedule_name);

TEST_P(StatusSchedule, HintsNeverHideWhatItShows) {
  const uint8_t interval = std::get<0>(GetParam());
  const Effect effect = std::get<1>(GetParam());
  // the slowest effect and wake animation that the settings allow
  for (const StatusInputs &inputs : {NO_WIFI, power_on(WIFI)}) {
    for (int values = 0; values < 32; values++) {
      SCOPED_TRACE(::testing::Message() << inputs.wifi << " " << values);
      StatusClock clock(inputs, true, 11 * 3600 + 48 * 60);
      // the same clock without states
      ClockDisplay plain = clock.display_;
      plain.set_status_display(false);
      // until 11:59:55, faster than the real loop
      while (clock.elapsed_ < 11 * MINUTE + 55 * SECOND) {
        clock.elapsed_ += SECOND;
        clock.display_.set_time(11, 59, 55, clock.now());
        clock.display_.update_status(inputs, clock.now());
      }
      for (ClockDisplay *display : {&clock.display_, &plain}) {
        display->set_wake_animation(SwitchAnimation::ROLL);
        display->set_switch_speed(25);
        display->set_effect_speed(50);
        display->set_display_effect(effect);
        display->set_display_interval(interval);
        display->set_date(24, 12, 2026);
        display->set_temperature(21.0f);
        display->set_pressure(1013.0f);
        display->set_humidity(34.0f);
        display->set_faces_per_turn(5);
        display->set_extra_face(Face::DATE, values & 1);
        display->set_extra_face(Face::TEMPERATURE, values & 2);
        display->set_extra_face(Face::PRESSURE, values & 4);
        display->set_extra_face(Face::HUMIDITY, values & 8);
        display->set_extra_face(Face::BINARY, values & 16);
      }
      int hints = 0;
      bool was_hint = false;
      for (uint32_t end = clock.elapsed_ + 75 * SECOND; clock.elapsed_ < end; clock.elapsed_ += TICK) {
        const uint32_t s = (11 * 3600 + 48 * 60 + clock.elapsed_ / 1000);
        const uint32_t now = clock.now();
        for (ClockDisplay *display : {&clock.display_, &plain})
          display->set_time(s / 3600, s / 60 % 60, s % 60, now, 1798000000 + s);
        clock.display_.update_status(inputs, now);
        const Digits shown = clock.display_.get_picture(now).digits, expected = plain.get_picture(now).digits;
        const bool is_hint = clock.display_.get_shown_state() != State::NONE;
        hints += is_hint && !was_hint;
        was_hint = is_hint;
        // only from second 53 to the end of the minute
        if (s % 60 < 53) {
          ASSERT_EQ(shown, expected) << s % 60;
        } else if (shown != expected) {
          ASSERT_EQ(expected, digit_pairs(s / 3600, s / 60 % 60, s % 60)) << s % 60;
        }
      }
      // all values and a face with this slow effect take until second 54.8: the hint is left out
      ASSERT_EQ(hints, effect == Effect::DECODE && values == 31 ? 0 : 1);
    }
  }
}

TEST(Status, TheTimeComesInAfterAHintIfThereIsTimeForIt) {
  StatusClock clock(NO_WIFI);
  clock.run_to(5 * MINUTE + 53 * SECOND + 2 * PASS);
  ASSERT_EQ(clock.display_.get_shown_state(), State::NONE);
  EXPECT_EQ(clock.get_digits()[5], BLANK);
  EXPECT_TRUE(clock.display_.is_animating());
  // it would go on until second 58.6, and with the slowest speed over the end of the minute
  clock.display_.set_switch_speed(10);
  clock.run_to(6 * MINUTE + 53 * SECOND + 2 * PASS);
  ASSERT_EQ(clock.display_.get_shown_state(), State::NONE);
  EXPECT_EQ(clock.get_digits(), clock.get_time_digits());
  // the same if the next nixie effect comes earlier than that
  clock.display_.set_switch_speed(100);
  clock.display_.set_display_interval(1);
  clock.display_.set_display_second(56);
  clock.run_to(7 * MINUTE + 53 * SECOND + 2 * PASS);
  ASSERT_EQ(clock.display_.get_shown_state(), State::NONE);
  EXPECT_EQ(clock.get_digits(), clock.get_time_digits());
}

TEST(Status, FacesAndScheduledValuesGoOnUnderneath) {
  StatusClock clock(power_on(WIFI));
  clock.display_.set_face(Face::UNIX, clock.now());
  clock.display_.set_humidity(34.0f);
  clock.display_.set_extra_face(Face::HUMIDITY, true);
  clock.display_.set_display_interval(0);
  clock.run_to(5 * MINUTE + 30 * SECOND + 500);
  EXPECT_EQ(clock.display_.get_shown_state(), State::PENDING);
  clock.inputs_ = power_on(WITH_HOME_ASSISTANT);
  clock.run(SECOND);
  EXPECT_EQ(clock.get_digits(), number_digits(34, 2));
  clock.run(SECOND);
  EXPECT_EQ(clock.get_digits(), number_digits((1798000000 + 12 * 3600 + 5 * 60 + 32) % 1000000, 6));
}

TEST(Status, NeverDelaysARestart) {
  StatusClock clock(NO_WIFI, false);
  RestartTimeout timeout(10 * MINUTE);
  clock.run_to(5 * SECOND);
  EXPECT_EQ(clock.display_.get_shown_state(), State::CONNECTING);
  EXPECT_FALSE(clock.display_.is_busy());
  clock.inputs_ = WIFI;
  clock.run(5 * SECOND);
  EXPECT_EQ(clock.display_.get_shown_state(), State::PENDING);
  EXPECT_FALSE(clock.display_.is_busy());
}

TEST(Status, TheWanderWearsTheTubesEvenly) {
  StatusClock clock(NO_WIFI, false);
  // 5 times there and back with all digits
  clock.run_to(MINUTE);
  double total = 0;
  for (uint8_t tube = 0; tube < TUBE_COUNT; tube++) {
    total += clock.wear_.get_lit_hours(tube);
    double digits = 0;
    for (uint8_t digit = 0; digit < 10; digit++) {
      digits += clock.wear_.get_lit_hours(tube, digit);
      // 5 steps of 200 ms, a bit less because of the blending
      EXPECT_NEAR(clock.wear_.get_lit_hours(tube, digit) * HOUR, 900, 120) << int(tube) << " " << int(digit);
    }
    EXPECT_NEAR(digits, clock.wear_.get_lit_hours(tube), 1e-9);
  }
  EXPECT_LE(total * HOUR, MINUTE);
  EXPECT_GE(total * HOUR, 0.8 * MINUTE);
  EXPECT_EQ(clock.dot_wear_.get_lit_hours(0), 0.0);
}

TEST(Status, TheTimesHoldWhenTheMillisecondsWrapAround) {
  const auto get_changes = [](const StatusInputs &inputs, uint32_t start) {
    Status status;
    Timeline changes;
    for (uint32_t t = 0; t < HOUR + 2 * MINUTE; t += TICK) {
      status.update(inputs, t / 1000 % 60, Occupied::NO, start + t);
      if (changes.empty() || changes.back().state != status.get_state())
        changes.push_back({t, status.get_state()});
    }
    return changes;
  };
  for (const StatusInputs &inputs : {power_on(NO_WIFI), power_on(WIFI)}) {
    const Timeline expected = get_changes(inputs, 1000000);
    EXPECT_GT(expected.size(), 50);
    for (const uint32_t start : {0U, 0U - 500, 0U - 15 * SECOND, 0U - 5 * MINUTE, 0U - 5 * MINUTE - 54 * SECOND, 0U - 30 * MINUTE})
      EXPECT_EQ(get_changes(inputs, start), expected) << start;
  }
}

TEST(Status, NothingComesBackAfter49Days) {
  constexpr uint32_t DAY = 24 * 3600;
  for (const StatusInputs &inputs : {power_on(NO_WIFI), power_on(WIFI), power_on(WITH_HOME_ASSISTANT)}) {
    Status status;
    uint32_t now = 0;
    for (uint32_t s = 0; s < 101 * DAY; s++, now += 1000) {
      status.update(inputs, s % 60, Occupied::NO, now);
      const State state = status.get_state();
      if (s < 3600)
        continue;
      ASSERT_EQ(state, !inputs.wifi && s % 60 >= 53 && s % 60 <= 55 ? State::WIFI_LOST : State::NONE) << s;
    }
  }
  // without a time it stays, and the address doesn't slide in again
  Status status;
  uint32_t now = 0;
  for (uint32_t s = 0; s < 101 * DAY; s++, now += 1000) {
    status.update(WIFI, 255, Occupied::NO, now);
    ASSERT_EQ(status.get_state(), State::PENDING);
    ASSERT_EQ(status.is_moving(), s == 0) << s;
  }
}

TEST(Status, TheSwitchTurnsAllOfItOffAndOn) {
  StatusClock clock(power_on(WIFI));
  clock.run_to(MINUTE);
  ASSERT_EQ(clock.display_.get_shown_state(), State::PENDING);
  clock.display_.set_status_display(false);
  clock.run(TICK);
  // without an animation
  EXPECT_FALSE(clock.display_.is_animating());
  EXPECT_EQ(clock.get_digits(), clock.get_time_digits());
  clock.run(MINUTE);
  EXPECT_EQ(clock.display_.get_shown_state(), State::NONE);
  clock.display_.set_status_display(true);
  clock.run(TICK);
  EXPECT_EQ(clock.display_.get_shown_state(), State::PENDING);
  EXPECT_TRUE(clock.display_.is_animating());

  // dark without a time, like before
  StatusClock dark(NO_WIFI, false);
  dark.display_.set_status_display(false);
  dark.run_to(10 * SECOND);
  EXPECT_EQ(dark.get_digits(), all_tubes(BLANK));
}
