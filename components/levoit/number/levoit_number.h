#pragma once

#include "esphome/core/component.h"
#include "esphome/components/number/number.h"
#include "esphome/components/levoit/levoit.h"

namespace esphome {
namespace levoit {

enum class LevoitNumberPurpose : uint8_t {
  ROOM_SIZE,
  TIMER,
  FAN_SPEED,
};

class LevoitNumber : public number::Number, public Component {
 public:
  LevoitNumber(Levoit *parent, LevoitNumberPurpose purpose) : parent_(parent), purpose_(purpose) {}
  void dump_config() override;

 protected:
  void control(float value) override;

  Levoit *parent_;
  LevoitNumberPurpose purpose_;
};

}  // namespace levoit
}  // namespace esphome
