#pragma once

#include <string>

#include "esphome/core/component.h"
#include "esphome/components/select/select.h"
#include "esphome/components/levoit/levoit.h"

namespace esphome {
namespace levoit {

enum class LevoitSelectPurpose : uint8_t {
  FAN_MODE,
  AUTO_MODE,
};

class LevoitSelect : public select::Select, public Component {
 public:
  LevoitSelect(Levoit *parent, LevoitSelectPurpose purpose) : parent_(parent), purpose_(purpose) {}
  void dump_config() override;

  void publish_fan_mode(FanMode mode);
  void publish_auto_mode(AutoMode mode);

 protected:
  void control(const std::string &value) override;

  Levoit *parent_;
  LevoitSelectPurpose purpose_;
};

}  // namespace levoit
}  // namespace esphome
