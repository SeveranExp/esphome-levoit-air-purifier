#include "levoit_select.h"

#include "esphome/core/log.h"

namespace esphome {
namespace levoit {

static const char *const TAG = "levoit.select";

void LevoitSelect::dump_config() { LOG_SELECT("", "Levoit Select", this); }

void LevoitSelect::publish_fan_mode(FanMode mode) {
  switch (mode) {
    case FanMode::MANUAL:
      this->publish_state("Manual");
      break;
    case FanMode::SLEEP:
      this->publish_state("Sleep");
      break;
    case FanMode::AUTO:
      this->publish_state("Auto");
      break;
  }
}

void LevoitSelect::publish_auto_mode(AutoMode mode) {
  switch (mode) {
    case AutoMode::DEFAULT:
      this->publish_state("Default");
      break;
    case AutoMode::QUIET:
      this->publish_state("Quiet");
      break;
    case AutoMode::EFFICIENT:
      this->publish_state("Efficient");
      break;
  }
}

void LevoitSelect::control(const std::string &value) {
  switch (this->purpose_) {
    case LevoitSelectPurpose::FAN_MODE:
      ESP_LOGD(TAG, "Setting Fan Mode = %s", value.c_str());
      if (value == "Manual") {
        this->parent_->set_fan_mode(FanMode::MANUAL);
      } else if (value == "Sleep") {
        this->parent_->set_fan_mode(FanMode::SLEEP);
      } else if (value == "Auto") {
        this->parent_->set_fan_mode(FanMode::AUTO);
      }
      break;
    case LevoitSelectPurpose::AUTO_MODE:
      ESP_LOGD(TAG, "Setting Auto Mode = %s", value.c_str());
      if (value == "Default") {
        this->parent_->set_auto_mode(AutoMode::DEFAULT);
      } else if (value == "Quiet") {
        this->parent_->set_auto_mode(AutoMode::QUIET);
      } else if (value == "Efficient") {
        this->parent_->set_auto_mode(AutoMode::EFFICIENT);
      }
      break;
  }
}

}  // namespace levoit
}  // namespace esphome
