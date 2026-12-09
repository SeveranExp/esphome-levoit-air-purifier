#pragma once

#include "esphome/core/component.h"
#include "esphome/components/fan/fan.h"
#include "esphome/components/levoit/levoit.h"

namespace esphome {
namespace levoit {

class LevoitFan : public Component, public fan::Fan {
 public:
  explicit LevoitFan(Levoit *parent) : parent_(parent) {}
  void setup() override;
  void dump_config() override;
  fan::FanTraits get_traits() override { return this->traits_; }

  void sync_from_status(const Core400SStatus &status);

 protected:
  void control(const fan::FanCall &call) override;

  Levoit *parent_;
  fan::FanTraits traits_;
  bool has_synced_{false};
};

}  // namespace levoit
}  // namespace esphome
