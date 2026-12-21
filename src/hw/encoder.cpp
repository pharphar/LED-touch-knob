// Samme aflæsning som src/bringup/bringup.cpp, som er verificeret på boardet.
#include <Arduino.h>
#include <driver/rtc_io.h>
#include <esp_timer.h>

#include <atomic>

#include "board/pins.h"
#include "hw/hw.h"

namespace hw {
namespace {

std::atomic<int32_t> count{0};
int32_t taken = 0;
esp_timer_handle_t timer = nullptr;

struct Channel {
  int pin;
  int8_t delta;
  uint8_t prev;
  uint8_t lowTicks;
};
Channel ch[2] = {{PIN_ENC_A, +1, 1, 0}, {PIN_ENC_B, -1, 1, 0}};

void poll(void*) {
  for (Channel& c : ch) {
    const uint8_t level = static_cast<uint8_t>(digitalRead(c.pin));
    if (level == 0) {
      c.lowTicks = (c.prev == 0 && c.lowTicks < 255) ? c.lowTicks + 1 : 0;
    } else {
      if (c.prev == 0 && c.lowTicks + 1 >= ENC_DEBOUNCE_TICKS) count += c.delta;
      c.lowTicks = 0;
    }
    c.prev = level;
  }
}

}  // namespace

void encoderBegin() {
  rtc_gpio_deinit(static_cast<gpio_num_t>(PIN_ENC_A));  // tilbage til digital GPIO efter deep sleep
  rtc_gpio_deinit(static_cast<gpio_num_t>(PIN_ENC_B));
  pinMode(PIN_ENC_A, INPUT);
  pinMode(PIN_ENC_B, INPUT);
  for (Channel& c : ch) c.prev = static_cast<uint8_t>(digitalRead(c.pin));
  const esp_timer_create_args_t args = {.callback = poll, .arg = nullptr,
                                        .dispatch_method = ESP_TIMER_TASK, .name = "enc",
                                        .skip_unhandled_events = true};
  esp_timer_create(&args, &timer);
  esp_timer_start_periodic(timer, ENC_POLL_US);
}

int16_t encoderTakeDetents() {
  const int32_t now = count.load();
  const int32_t d = now - taken;
  taken = now;
  return static_cast<int16_t>(d);
}

}  // namespace hw
