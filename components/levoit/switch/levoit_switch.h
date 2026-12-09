#pragma once

#include "esphome/core/component.h"
#include "esphome/components/switch/switch.h"
#include "esphome/components/levoit/levoit.h"

namespace esphome {
namespace levoit {

enum class LevoitSwitchPurpose : uint8_t {
  POWER,
  DISPLAY_ON,
  DISPLAY_LOCK,
};

class LevoitSwitch : public switch_::Switch, public Component {
 public:
  LevoitSwitch(Levoit *parent, LevoitSwitchPurpose purpose) : parent_(parent), purpose_(purpose) {}
  void dump_config() override;

 protected:
  void write_state(bool state) override;

  Levoit *parent_;
  LevoitSwitchPurpose purpose_;
};

}  // namespace levoit
}  // namespace esphome
