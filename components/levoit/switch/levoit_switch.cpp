#include "levoit_switch.h"

#include "esphome/core/log.h"

namespace esphome {
namespace levoit {

static const char *const TAG = "levoit.switch";

void LevoitSwitch::dump_config() { LOG_SWITCH("", "Levoit Switch", this); }

void LevoitSwitch::write_state(bool state) {
  switch (this->purpose_) {
    case LevoitSwitchPurpose::POWER:
      ESP_LOGD(TAG, "Setting Master Power = %s", ONOFF(state));
      this->parent_->set_power(state);
      break;
    case LevoitSwitchPurpose::DISPLAY_ON:
      ESP_LOGD(TAG, "Setting Display On = %s", ONOFF(state));
      this->parent_->set_display(state);
      break;
    case LevoitSwitchPurpose::DISPLAY_LOCK:
      ESP_LOGD(TAG, "Setting Display Lock = %s", ONOFF(state));
      this->parent_->set_display_lock(state);
      break;
  }
}

}  // namespace levoit
}  // namespace esphome
