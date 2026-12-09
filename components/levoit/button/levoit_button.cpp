#include "levoit_button.h"

#include "esphome/core/log.h"

namespace esphome {
namespace levoit {

static const char *const TAG = "levoit.button";

void LevoitButton::dump_config() { LOG_BUTTON("", "Levoit Button", this); }

void LevoitButton::press_action() {
  switch (this->purpose_) {
    case LevoitButtonPurpose::FILTER_RESET:
      ESP_LOGI(TAG, "Sending Filter Reset command");
      this->parent_->reset_filter();
      break;
  }
}

}  // namespace levoit
}  // namespace esphome
