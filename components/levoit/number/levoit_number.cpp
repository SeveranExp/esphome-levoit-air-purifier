#include "levoit_number.h"

#include <cmath>

#include "esphome/core/log.h"

namespace esphome {
namespace levoit {

static const char *const TAG = "levoit.number";

void LevoitNumber::dump_config() { LOG_NUMBER("", "Levoit Number", this); }

void LevoitNumber::control(float value) {
  switch (this->purpose_) {
    case LevoitNumberPurpose::ROOM_SIZE:
      ESP_LOGD(TAG, "Setting Efficient Auto Room Size = %.0f m²", value);
      this->parent_->set_room_size_m2(value);
      break;
    case LevoitNumberPurpose::FAN_SPEED: {
      const float clamped = value < 0.0f ? 0.0f : (value > 4.0f ? 4.0f : value);
      const uint8_t speed = static_cast<uint8_t>(lroundf(clamped));
      if (speed == 0) {
        ESP_LOGI(TAG, "Fan speed 0 -> turning purifier OFF");
        this->parent_->set_power(false);
        break;
      }
      ESP_LOGI(TAG, "Setting fan speed = %u", speed);
      if (!this->parent_->has_status() || !this->parent_->status().power) {
        this->parent_->set_power(true);
      }
      // The Core 400S MCU only honors the manual speed command in Manual mode
      if (!this->parent_->has_status() || this->parent_->status().fan_mode != FanMode::MANUAL) {
        this->parent_->set_fan_mode(FanMode::MANUAL);
      }
      this->parent_->set_fan_speed(speed);
      break;
    }
    case LevoitNumberPurpose::TIMER: {
      const float clamped = value < 0.0f ? 0.0f : (value > 720.0f ? 720.0f : value);
      const uint16_t minutes = static_cast<uint16_t>(lroundf(clamped));
      ESP_LOGD(TAG, "Setting Off Timer = %u min", minutes);
      this->parent_->set_timer_minutes(minutes);
      break;
    }
  }
}

}  // namespace levoit
}  // namespace esphome
