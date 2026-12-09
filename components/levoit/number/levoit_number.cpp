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
