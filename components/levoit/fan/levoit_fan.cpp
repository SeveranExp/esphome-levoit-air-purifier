#include "levoit_fan.h"

#include <cstring>

#include "esphome/core/log.h"

namespace esphome {
namespace levoit {

static const char *const TAG = "levoit.fan";

void LevoitFan::setup() {
  // No speed support on the fan entity: speed is exposed solely via the fan_speed number
  // (0..4, 0 = off), because ESPHome clamps fan speed_level to >= 1 and openHAB types it as a dimmer.
  this->traits_ = fan::FanTraits(false, false, false, 4);
  this->set_supported_preset_modes({"Manual", "Sleep", "Auto"});
  this->wire_preset_modes_(this->traits_);
}

void LevoitFan::dump_config() { LOG_FAN("", "Levoit Fan", this); }

void LevoitFan::sync_from_status(const Core400SStatus &status) {
  const char *target_preset = "Manual";
  int target_speed = 0;

  switch (status.fan_mode) {
    case FanMode::MANUAL:
      target_preset = "Manual";
      if (status.power) {
        target_speed = (status.actual_fan_speed >= 1 && status.actual_fan_speed <= 4) ? status.actual_fan_speed
                                                                                      : status.manual_fan_speed;
      } else {
        // Keep remembered manual speed while off so turning ON without speed/preset resumes cleanly
        target_speed = status.manual_fan_speed;
      }
      break;
    case FanMode::AUTO:
      target_preset = "Auto";
      target_speed = status.power ? status.actual_fan_speed : 0;
      break;
    case FanMode::SLEEP:
      target_preset = "Sleep";
      target_speed = 0;
      break;
  }

  const bool preset_changed = this->set_preset_mode_(target_preset);
  if (!this->has_synced_ || this->state != status.power || this->speed != target_speed || preset_changed) {
    this->state = status.power;
    this->speed = target_speed;
    this->has_synced_ = true;
    this->publish_state();
  }
}

void LevoitFan::control(const fan::FanCall &call) {
  if (call.get_state().has_value() && !(*call.get_state())) {
    ESP_LOGI(TAG, "Turning fan OFF");
    this->parent_->set_power(false);
    return;
  }

  if (call.get_speed().has_value() && *call.get_speed() == 0) {
    ESP_LOGI(TAG, "Fan speed 0 -> turning fan OFF (speed_level=0)");
    this->parent_->set_power(false);
    return;
  }

  const bool currently_off = !this->parent_->has_status() || !this->parent_->status().power;

  if (call.has_preset_mode()) {
    const char *mode = call.get_preset_mode();
    ESP_LOGD(TAG, "Setting fan preset mode = %s", mode);
    if (currently_off) {
      this->parent_->set_power(true);
    }
    if (std::strcmp(mode, "Manual") == 0) {
      this->parent_->set_fan_mode(FanMode::MANUAL);
      if (call.get_speed().has_value()) {
        this->parent_->set_fan_speed(static_cast<uint8_t>(*call.get_speed()));
      }
    } else if (std::strcmp(mode, "Auto") == 0) {
      this->parent_->set_fan_mode(FanMode::AUTO);
    } else if (std::strcmp(mode, "Sleep") == 0) {
      this->parent_->set_fan_mode(FanMode::SLEEP);
    }
    return;
  }

  if (call.get_speed().has_value()) {
    const uint8_t target_speed = static_cast<uint8_t>(*call.get_speed());
    ESP_LOGI(TAG, "Setting fan manual speed = %u", target_speed);
    if (currently_off) {
      this->parent_->set_power(true);
    }
    // The Core 400S MCU only honors the manual speed command in Manual mode;
    // switch first when in Auto/Sleep, otherwise the speed change is ignored.
    if (!this->parent_->has_status() || this->parent_->status().fan_mode != FanMode::MANUAL) {
      this->parent_->set_fan_mode(FanMode::MANUAL);
    }
    this->parent_->set_fan_speed(target_speed);
    return;
  }

  if (call.get_state().has_value() && *call.get_state()) {
    // Power ON only: let the Core 400S MCU resume its previous mode and speed
    ESP_LOGI(TAG, "Turning fan ON (resuming previous mode)");
    this->parent_->set_power(true);
  }
}

}  // namespace levoit
}  // namespace esphome
