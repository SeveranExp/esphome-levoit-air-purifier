#pragma once

#include <cstdint>
#include <deque>
#include <string>

#include "esphome/core/component.h"
#include "esphome/core/defines.h"
#include "esphome/core/helpers.h"
#include "esphome/core/preferences.h"
#include "esphome/components/uart/uart.h"

#ifdef USE_SENSOR
#include "esphome/components/sensor/sensor.h"
#endif
#ifdef USE_BINARY_SENSOR
#include "esphome/components/binary_sensor/binary_sensor.h"
#endif
#ifdef USE_TEXT_SENSOR
#include "esphome/components/text_sensor/text_sensor.h"
#endif

namespace esphome {
namespace levoit {

class LevoitFan;
class LevoitSwitch;
class LevoitSelect;
class LevoitNumber;

enum class FanMode : uint8_t {
  MANUAL = 0,
  SLEEP = 1,
  AUTO = 2,
};

enum class AutoMode : uint8_t {
  DEFAULT = 0,
  QUIET = 1,
  EFFICIENT = 2,
};

enum class WifiLedMode : uint8_t {
  UNKNOWN = 0,
  OFF = 1,
  BLINK = 2,
  SOLID = 3,
};

struct Core400SStatus {
  uint8_t mcu_major{0};
  uint8_t mcu_minor{0};
  uint8_t mcu_patch{0};
  bool power{false};
  FanMode fan_mode{FanMode::MANUAL};
  uint8_t actual_fan_speed{0};  // 0 = off/sleep/idle, 1..4 = low..turbo
  uint8_t manual_fan_speed{1};  // 1..4 remembered manual speed
  bool display_lit{false};      // physical backlight (0x64 / 0x00)
  bool display_on{false};       // display setting (persists across sleep/off)
  bool filter_led{false};       // payload[10]: panel check-filter LED
  uint8_t air_quality{0};       // 1..4 (Very Good..Bad)
  uint16_t pm25_raw{0xFFFF};    // 0..1000 valid, 0xFFFE warmup, 0xFFFF standby
  bool display_lock{false};
  AutoMode auto_mode{AutoMode::DEFAULT};
  uint16_t room_size_raw{0};    // LE16 raw efficiency area
  uint8_t sensor_error{0};      // 0 = OK, non-zero = sensor error (e.g. 0x02)
};

class Levoit : public Component, public uart::UARTDevice {
 public:
  // Run after UART (BUS) and entity registrations (DATA)
  float get_setup_priority() const override { return setup_priority::LATE; }
  void setup() override;
  void loop() override;
  void dump_config() override;

  // Configuration setters
  void set_command_delay(uint32_t delay_ms) { this->command_delay_ms_ = delay_ms; }
  void set_command_timeout(uint32_t timeout_ms) { this->command_timeout_ms_ = timeout_ms; }
  void set_status_poll_seconds(uint32_t seconds) { this->status_poll_seconds_ = seconds; }
  void set_pm25_hold_on_standby(bool hold) { this->pm25_hold_on_standby_ = hold; }
  void set_filter_min_lifetime_hours(uint32_t hours) { this->filter_min_lifetime_min_ = hours * 60UL; }
  void set_filter_max_lifetime_hours(uint32_t hours) { this->filter_max_lifetime_min_ = hours * 60UL; }
  void set_filter_initial_runtime_hours(uint32_t hours) { this->filter_initial_runtime_min_ = hours * 60UL; }
  void set_allow_panel_filter_reset(bool allow) { this->allow_panel_filter_reset_ = allow; }

  // Entity registration setters
#ifdef USE_FAN
  void set_fan(LevoitFan *fan) { this->fan_ = fan; }
#endif
#ifdef USE_SWITCH
  void set_power_switch(LevoitSwitch *sw) { this->power_switch_ = sw; }
  void set_display_on_switch(LevoitSwitch *sw) { this->display_on_switch_ = sw; }
  void set_display_lock_switch(LevoitSwitch *sw) { this->display_lock_switch_ = sw; }
#endif
#ifdef USE_SELECT
  void set_fan_mode_select(LevoitSelect *sel) { this->fan_mode_select_ = sel; }
  void set_auto_mode_select(LevoitSelect *sel) { this->auto_mode_select_ = sel; }
#endif
#ifdef USE_NUMBER
  void set_room_size_number(LevoitNumber *num) { this->room_size_number_ = num; }
  void set_timer_number(LevoitNumber *num) { this->timer_number_ = num; }
  void set_fan_speed_number(LevoitNumber *num) { this->fan_speed_number_ = num; }
#endif

#ifdef USE_SENSOR
  void set_pm25_sensor(sensor::Sensor *s) { this->pm25_sensor_ = s; }
  void set_air_quality_sensor(sensor::Sensor *s) { this->air_quality_sensor_ = s; }
  void set_timer_remaining_sensor(sensor::Sensor *s) { this->timer_remaining_sensor_ = s; }
  void set_filter_life_sensor(sensor::Sensor *s) { this->filter_life_sensor_ = s; }
  void set_filter_runtime_sensor(sensor::Sensor *s) { this->filter_runtime_sensor_ = s; }
#endif

#ifdef USE_BINARY_SENSOR
  void set_pm25_sensor_active_binary_sensor(binary_sensor::BinarySensor *bs) { this->pm25_active_bs_ = bs; }
  void set_pm25_sensor_error_binary_sensor(binary_sensor::BinarySensor *bs) { this->pm25_error_bs_ = bs; }
  void set_filter_low_binary_sensor(binary_sensor::BinarySensor *bs) { this->filter_low_bs_ = bs; }
  void set_filter_led_binary_sensor(binary_sensor::BinarySensor *bs) { this->filter_led_bs_ = bs; }
  void set_display_lit_binary_sensor(binary_sensor::BinarySensor *bs) { this->display_lit_bs_ = bs; }
  void set_mcu_connected_binary_sensor(binary_sensor::BinarySensor *bs) { this->mcu_connected_bs_ = bs; }
#endif

#ifdef USE_TEXT_SENSOR
  void set_mcu_version_text_sensor(text_sensor::TextSensor *ts) { this->mcu_version_ts_ = ts; }
  void set_air_quality_text_sensor(text_sensor::TextSensor *ts) { this->air_quality_text_ts_ = ts; }
#endif

  // State queries
  bool has_status() const { return this->has_status_; }
  const Core400SStatus &status() const { return this->status_; }

  // Verified Core 400S control commands
  void set_power(bool on);
  void set_fan_mode(FanMode mode);
  void set_fan_speed(uint8_t speed);
  void set_display(bool on);
  void set_display_lock(bool locked);
  void set_auto_mode(AutoMode mode);
  void set_room_size_m2(float m2);
  void set_timer_minutes(uint16_t minutes);
  void reset_filter();
  void request_status();
  void request_timer_status();

  // Core 400S room size conversion: verified from raw captures (raw = round(sqft * 1.89) = round(m2 * 20.3438))
  static constexpr float CORE400S_RAW_PER_M2 = 20.3438f;
  static constexpr uint16_t DEFAULT_ROOM_SIZE_RAW = 610;  // ~30 m² (~323 ft²)
  static uint16_t encode_room_size_m2(float m2);
  static float decode_room_size_m2(uint16_t raw);

 protected:
  static constexpr uint8_t FRAME_START = 0xA5;
  static constexpr uint8_t PKT_ACK = 0x12;
  static constexpr uint8_t PKT_SEND = 0x22;
  static constexpr uint8_t PKT_ERROR = 0x52;

  static constexpr uint32_t CMD_STATUS_PUSH = 0x01B040;
  static constexpr uint32_t CMD_STATUS_REQUEST = 0x01B140;
  // Inbound-only push ID used by older Core MCU firmware revisions (never transmitted by ESP32)
  static constexpr uint32_t CMD_STATUS_ALT = 0x013040;
  static constexpr uint32_t CMD_SET_POWER = 0x0100A0;
  static constexpr uint32_t CMD_SET_FAN_SPEED = 0x0160A2;
  static constexpr uint32_t CMD_SET_FAN_MODE = 0x01E0A5;
  static constexpr uint32_t CMD_SET_AUTO_MODE = 0x01E6A5;
  static constexpr uint32_t CMD_SET_DISPLAY = 0x0105A1;
  static constexpr uint32_t CMD_SET_DISPLAY_LOCK = 0x0100D1;
  static constexpr uint32_t CMD_SET_WIFI_LED = 0x0129A1;
  static constexpr uint32_t CMD_SET_FILTER_LED = 0x01E2A5;
  static constexpr uint32_t CMD_RESET_FILTER = 0x01E4A5;
  static constexpr uint32_t CMD_SET_TIMER = 0x0164A2;
  static constexpr uint32_t CMD_TIMER_REQUEST = 0x0165A2;
  static constexpr uint32_t CMD_TIMER_PUSH = 0x0166A2;

  // Core 400S 19-byte status payload byte offsets (after 3-byte cmd_id)
  static constexpr size_t MIN_STATUS_PAYLOAD_LEN = 19;
  static constexpr size_t IDX_MCU_PATCH = 1;
  static constexpr size_t IDX_MCU_MINOR = 2;
  static constexpr size_t IDX_MCU_MAJOR = 3;
  static constexpr size_t IDX_POWER = 4;
  static constexpr size_t IDX_FAN_MODE = 5;
  static constexpr size_t IDX_ACTUAL_SPEED = 6;
  static constexpr size_t IDX_MANUAL_SPEED = 7;
  static constexpr size_t IDX_DISPLAY_LIT = 8;
  static constexpr size_t IDX_DISPLAY_ON = 9;
  static constexpr size_t IDX_FILTER_LED = 10;
  static constexpr size_t IDX_AIR_QUALITY = 11;
  static constexpr size_t IDX_PM25_LO = 12;
  static constexpr size_t IDX_PM25_HI = 13;
  static constexpr size_t IDX_DISPLAY_LOCK = 14;
  static constexpr size_t IDX_AUTO_MODE = 15;
  static constexpr size_t IDX_ROOM_SIZE_LO = 16;
  static constexpr size_t IDX_ROOM_SIZE_HI = 17;
  static constexpr size_t IDX_SENSOR_ERROR = 18;

  static constexpr size_t MAX_FRAME_PAYLOAD = 64;
  static constexpr size_t MAX_TX_PAYLOAD = 16;
  static constexpr size_t MAX_TX_QUEUE = 16;
  static constexpr uint8_t MAX_TX_RETRIES = 3;
  static constexpr uint32_t RX_INTERBYTE_TIMEOUT_MS = 100;
  static constexpr uint32_t STATUS_STALE_TIMEOUT_MS = 90000UL;     // Fallback poll if >90s without status
  static constexpr uint32_t MCU_OFFLINE_TIMEOUT_MS = 180000UL;     // Mark MCU disconnected after 3 min silent
  static constexpr uint32_t WIFI_LED_RESYNC_INTERVAL_MS = 300000UL; // Re-assert Wi-Fi LED every 5 min

  struct TxCommand {
    uint32_t cmd_id{0};
    uint8_t payload[MAX_TX_PAYLOAD]{};
    uint8_t payload_len{0};
    uint8_t attempts{0};
  };

  void enqueue_command_(uint32_t cmd_id, const uint8_t *payload, uint8_t payload_len);
  void send_frame_(uint8_t pkt_type, uint8_t seq, uint32_t cmd_id, const uint8_t *payload, uint8_t payload_len);
  void send_ack_(uint32_t cmd_id, uint8_t rx_seq);

  void process_rx_();
  void process_rx_byte_(uint8_t byte, uint32_t now);
  void handle_frame_(uint8_t pkt_type, uint8_t seq, uint32_t cmd_id, const uint8_t *payload, size_t payload_len);
  void handle_status_payload_(const uint8_t *payload, size_t len);
  void handle_timer_payload_(const uint8_t *payload, size_t len);

  void process_tx_(uint32_t now);
  void update_wifi_led_(uint32_t now);
  void update_polling_(uint32_t now);
  void init_filter_tracking_();
  void update_filter_tracking_(uint32_t now);
  void reset_filter_stats_();
  void save_filter_state_();
  void publish_filter_state_();
  uint8_t calc_filter_life_percent_() const;
  void set_filter_led_(bool on);

  struct FilterPersistState {
    uint32_t use_minutes{0};
    uint32_t dust{0};
  };

  // Configuration
  uint32_t command_delay_ms_{100};
  uint32_t command_timeout_ms_{250};
  uint32_t status_poll_seconds_{0};
  bool pm25_hold_on_standby_{true};
  uint32_t filter_min_lifetime_min_{4380UL * 60UL};  // 6 months
  uint32_t filter_max_lifetime_min_{8760UL * 60UL};  // 12 months
  uint32_t filter_initial_runtime_min_{0};
  bool allow_panel_filter_reset_{true};

  // RX state machine (fixed buffer, no heap churn)
  uint8_t rx_buf_[6 + MAX_FRAME_PAYLOAD]{};
  size_t rx_pos_{0};
  uint32_t last_rx_byte_ms_{0};

  // TX queue & in-flight state
  std::deque<TxCommand> tx_queue_;
  bool tx_in_flight_{false};
  TxCommand current_tx_{};
  uint8_t tx_seq_{0};
  uint8_t in_flight_seq_{0};
  uint32_t tx_sent_ms_{0};
  uint32_t last_tx_complete_ms_{0};

  // Maintenance / polling timestamps
  bool initial_poll_sent_{false};
  uint32_t boot_ms_{0};
  uint32_t last_status_rx_ms_{0};
  uint32_t last_status_poll_ms_{0};
  uint32_t last_fallback_poll_ms_{0};
  uint32_t last_timer_poll_ms_{0};
  uint32_t last_wifi_check_ms_{0};
  uint32_t last_wifi_led_send_ms_{0};
  WifiLedMode wifi_led_mode_{WifiLedMode::UNKNOWN};
  bool has_published_mcu_connected_{false};
  bool last_published_mcu_connected_{false};

  // Decoded device state
  bool has_status_{false};
  Core400SStatus status_{};
  bool has_valid_pm25_{false};
  uint16_t last_valid_pm25_{0};
  bool pm25_published_nan_{false};
  bool has_published_aqi_{false};
  uint8_t last_published_aqi_{0};
  bool has_published_aqi_text_{false};
  uint8_t last_published_aqi_text_{0};
  bool has_published_display_lit_{false};
  bool last_published_display_lit_{false};
  bool has_published_pm25_active_{false};
  bool last_published_pm25_active_{false};
  bool has_published_pm25_error_{false};
  bool last_published_pm25_error_{false};
  bool has_published_mcu_version_{false};
  uint16_t cached_room_size_raw_{DEFAULT_ROOM_SIZE_RAW};
  uint16_t last_published_room_size_raw_{0};
  bool has_published_room_size_{false};
  uint32_t timer_remaining_sec_{0};
  bool has_published_timer_{false};
  bool has_published_fan_speed_number_{false};
  float last_published_fan_speed_number_{-1.0f};
  uint16_t last_published_timer_rem_min_{0xFFFF};
  uint16_t last_published_timer_init_min_{0xFFFF};

  // NVS-persisted filter life tracking (stock-style runtime + fan_speed x PM2.5 dust model)
  ESPPreferenceObject filter_pref_;
  uint32_t filter_use_minutes_{0};
  uint32_t filter_dust_{0};
  uint32_t last_filter_tick_ms_{0};
  uint8_t filter_ticks_10s_{0};
  bool filter_was_powered_{false};
  int32_t filter_high_pm_minutes_{-1};
  bool filter_use_ref_rate_{false};
  bool filter_led_sync_attempted_{false};
  bool filter_led_last_desired_{false};
  bool has_published_filter_led_{false};
  bool last_published_filter_led_{false};
  bool has_published_filter_low_{false};
  bool last_published_filter_low_{false};
  uint8_t last_published_filter_life_{0xFF};
  uint32_t last_published_filter_minutes_{0xFFFFFFFF};

  // Entity pointers
#ifdef USE_FAN
  LevoitFan *fan_{nullptr};
#endif
#ifdef USE_SWITCH
  LevoitSwitch *power_switch_{nullptr};
  LevoitSwitch *display_on_switch_{nullptr};
  LevoitSwitch *display_lock_switch_{nullptr};
#endif
#ifdef USE_SELECT
  LevoitSelect *fan_mode_select_{nullptr};
  LevoitSelect *auto_mode_select_{nullptr};
#endif
#ifdef USE_NUMBER
  LevoitNumber *room_size_number_{nullptr};
  LevoitNumber *timer_number_{nullptr};
  LevoitNumber *fan_speed_number_{nullptr};
#endif

#ifdef USE_SENSOR
  sensor::Sensor *pm25_sensor_{nullptr};
  sensor::Sensor *air_quality_sensor_{nullptr};
  sensor::Sensor *timer_remaining_sensor_{nullptr};
  sensor::Sensor *filter_life_sensor_{nullptr};
  sensor::Sensor *filter_runtime_sensor_{nullptr};
#endif

#ifdef USE_BINARY_SENSOR
  binary_sensor::BinarySensor *pm25_active_bs_{nullptr};
  binary_sensor::BinarySensor *pm25_error_bs_{nullptr};
  binary_sensor::BinarySensor *filter_low_bs_{nullptr};
  binary_sensor::BinarySensor *filter_led_bs_{nullptr};
  binary_sensor::BinarySensor *display_lit_bs_{nullptr};
  binary_sensor::BinarySensor *mcu_connected_bs_{nullptr};
#endif

#ifdef USE_TEXT_SENSOR
  text_sensor::TextSensor *mcu_version_ts_{nullptr};
  text_sensor::TextSensor *air_quality_text_ts_{nullptr};
#endif
};

}  // namespace levoit
}  // namespace esphome
