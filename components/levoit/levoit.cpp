#include "levoit.h"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "esphome/core/application.h"
#include "esphome/core/log.h"
#include "esphome/components/network/util.h"
#ifdef USE_API
#include "esphome/components/api/api_server.h"
#endif
#ifdef USE_MQTT
#include "esphome/components/mqtt/mqtt_client.h"
#endif

#ifdef USE_FAN
#include "fan/levoit_fan.h"
#endif
#ifdef USE_SWITCH
#include "switch/levoit_switch.h"
#endif
#ifdef USE_SELECT
#include "select/levoit_select.h"
#endif
#ifdef USE_NUMBER
#include "number/levoit_number.h"
#endif

namespace esphome {
namespace levoit {

static const char *const TAG = "levoit";

void Levoit::setup() {
  ESP_LOGI(TAG, "Setting up Levoit Core 400S (single-threaded UART driver)");
  this->boot_ms_ = millis();
  this->last_rx_byte_ms_ = this->boot_ms_;
  this->last_wifi_check_ms_ = this->boot_ms_;
  this->last_status_poll_ms_ = this->boot_ms_;
  this->last_fallback_poll_ms_ = this->boot_ms_;
  this->last_timer_poll_ms_ = this->boot_ms_;
  this->last_filter_tick_ms_ = this->boot_ms_;
  if (this->filter_max_lifetime_min_ < this->filter_min_lifetime_min_) {
    this->filter_max_lifetime_min_ = this->filter_min_lifetime_min_;
  }
  this->init_filter_tracking_();
}

void Levoit::dump_config() {
  ESP_LOGCONFIG(TAG, "Levoit Core 400S:");
  ESP_LOGCONFIG(TAG, "  Command Delay: %u ms", (unsigned) this->command_delay_ms_);
  ESP_LOGCONFIG(TAG, "  Command Timeout: %u ms", (unsigned) this->command_timeout_ms_);
  ESP_LOGCONFIG(TAG, "  Status Poll Interval: %u s", (unsigned) this->status_poll_seconds_);
  ESP_LOGCONFIG(TAG, "  PM2.5 Hold On Standby: %s", YESNO(this->pm25_hold_on_standby_));
  ESP_LOGCONFIG(TAG, "  Filter Lifetime Window: %u - %u h (current: %u%%, %.1f h)",
                (unsigned) (this->filter_min_lifetime_min_ / 60UL), (unsigned) (this->filter_max_lifetime_min_ / 60UL),
                (unsigned) this->calc_filter_life_percent_(), this->filter_use_minutes_ / 60.0f);
  ESP_LOGCONFIG(TAG, "  Allow Panel Filter Reset: %s", YESNO(this->allow_panel_filter_reset_));
#ifdef USE_SENSOR
  LOG_SENSOR("  ", "PM2.5", this->pm25_sensor_);
  LOG_SENSOR("  ", "Air Quality Index", this->air_quality_sensor_);
  LOG_SENSOR("  ", "Timer Remaining", this->timer_remaining_sensor_);
  LOG_SENSOR("  ", "Filter Life", this->filter_life_sensor_);
  LOG_SENSOR("  ", "Filter Runtime", this->filter_runtime_sensor_);
#endif
#ifdef USE_BINARY_SENSOR
  LOG_BINARY_SENSOR("  ", "PM2.5 Sensor Active", this->pm25_active_bs_);
  LOG_BINARY_SENSOR("  ", "PM2.5 Sensor Error", this->pm25_error_bs_);
  LOG_BINARY_SENSOR("  ", "Filter Low", this->filter_low_bs_);
  LOG_BINARY_SENSOR("  ", "Filter LED", this->filter_led_bs_);
  LOG_BINARY_SENSOR("  ", "Display Lit", this->display_lit_bs_);
  LOG_BINARY_SENSOR("  ", "MCU Connected", this->mcu_connected_bs_);
#endif
#ifdef USE_TEXT_SENSOR
  LOG_TEXT_SENSOR("  ", "MCU Version", this->mcu_version_ts_);
  LOG_TEXT_SENSOR("  ", "Air Quality Text", this->air_quality_text_ts_);
#endif
}

void Levoit::loop() {
  const uint32_t now = millis();
  this->process_rx_();
  this->process_tx_(now);
  this->update_wifi_led_(now);
  this->update_polling_(now);
  this->update_filter_tracking_(now);
}

// --- Room size conversion (Core 400S verified against stock captures) ---

uint16_t Levoit::encode_room_size_m2(float m2) {
  if (m2 < 10.0f) {
    m2 = 10.0f;
  } else if (m2 > 98.0f) {
    m2 = 98.0f;
  }
  return static_cast<uint16_t>(lroundf(m2 * CORE400S_RAW_PER_M2));
}

float Levoit::decode_room_size_m2(uint16_t raw) {
  return roundf(static_cast<float>(raw) / CORE400S_RAW_PER_M2);
}

// --- Public control commands ---

void Levoit::set_power(bool on) {
  ESP_LOGI(TAG, "Power -> %s", ONOFF(on));
  const uint8_t payload[2] = {0x00, static_cast<uint8_t>(on ? 0x01 : 0x00)};
  this->enqueue_command_(CMD_SET_POWER, payload, sizeof(payload));
}

void Levoit::set_fan_mode(FanMode mode) {
  const uint8_t payload[2] = {0x00, static_cast<uint8_t>(mode)};
  this->enqueue_command_(CMD_SET_FAN_MODE, payload, sizeof(payload));
}

void Levoit::set_fan_speed(uint8_t speed) {
  if (speed < 1) {
    speed = 1;
  } else if (speed > 4) {
    speed = 4;
  }
  const uint8_t payload[4] = {0x00, 0x00, 0x01, speed};
  this->enqueue_command_(CMD_SET_FAN_SPEED, payload, sizeof(payload));
}

void Levoit::set_display(bool on) {
  const uint8_t payload[2] = {0x00, static_cast<uint8_t>(on ? 0x64 : 0x00)};
  this->enqueue_command_(CMD_SET_DISPLAY, payload, sizeof(payload));
}

void Levoit::set_display_lock(bool locked) {
  const uint8_t payload[2] = {0x00, static_cast<uint8_t>(locked ? 0x01 : 0x00)};
  this->enqueue_command_(CMD_SET_DISPLAY_LOCK, payload, sizeof(payload));
}

void Levoit::set_auto_mode(AutoMode mode) {
  uint8_t payload[4] = {0x00, static_cast<uint8_t>(mode), 0x00, 0x00};
  if (mode == AutoMode::EFFICIENT) {
    const uint16_t raw = (this->cached_room_size_raw_ > 0) ? this->cached_room_size_raw_ : DEFAULT_ROOM_SIZE_RAW;
    payload[2] = static_cast<uint8_t>(raw & 0xFF);
    payload[3] = static_cast<uint8_t>((raw >> 8) & 0xFF);
  }
  this->enqueue_command_(CMD_SET_AUTO_MODE, payload, sizeof(payload));
}

void Levoit::set_room_size_m2(float m2) {
  const uint16_t raw = encode_room_size_m2(m2);
  this->cached_room_size_raw_ = raw;
  const uint8_t payload[4] = {
      0x00,
      static_cast<uint8_t>(AutoMode::EFFICIENT),
      static_cast<uint8_t>(raw & 0xFF),
      static_cast<uint8_t>((raw >> 8) & 0xFF),
  };
  this->enqueue_command_(CMD_SET_AUTO_MODE, payload, sizeof(payload));
#ifdef USE_NUMBER
  if (this->room_size_number_ != nullptr &&
      (!this->has_published_room_size_ || this->last_published_room_size_raw_ != raw)) {
    this->last_published_room_size_raw_ = raw;
    this->has_published_room_size_ = true;
    this->room_size_number_->publish_state(decode_room_size_m2(raw));
  }
#endif
}

void Levoit::set_timer_minutes(uint16_t minutes) {
  if (minutes > 720) {
    minutes = 720;
  }
  const uint32_t secs = static_cast<uint32_t>(minutes) * 60UL;
  const uint8_t payload[5] = {
      0x00,
      static_cast<uint8_t>(secs & 0xFF),
      static_cast<uint8_t>((secs >> 8) & 0xFF),
      static_cast<uint8_t>((secs >> 16) & 0xFF),
      static_cast<uint8_t>((secs >> 24) & 0xFF),
  };
  this->enqueue_command_(CMD_SET_TIMER, payload, sizeof(payload));
  this->request_timer_status();
}

void Levoit::reset_filter() {
  const uint8_t payload[2] = {0x00, 0x00};
  this->enqueue_command_(CMD_RESET_FILTER, payload, sizeof(payload));
  this->reset_filter_stats_();
}

void Levoit::set_filter_led_(bool on) {
  const uint8_t payload[2] = {0x00, static_cast<uint8_t>(on ? 0x01 : 0x00)};
  this->enqueue_command_(CMD_SET_FILTER_LED, payload, sizeof(payload));
}

void Levoit::request_status() {
  const uint8_t payload[1] = {0x00};
  this->enqueue_command_(CMD_STATUS_REQUEST, payload, sizeof(payload));
}

void Levoit::request_timer_status() {
  const uint8_t payload[1] = {0x00};
  this->enqueue_command_(CMD_TIMER_REQUEST, payload, sizeof(payload));
}

// --- TX framing & queue ---

void Levoit::enqueue_command_(uint32_t cmd_id, const uint8_t *payload, uint8_t payload_len) {
  if (payload_len > MAX_TX_PAYLOAD) {
    ESP_LOGE(TAG, "Command 0x%06X payload_len %u exceeds max %u", (unsigned) cmd_id, payload_len,
             (unsigned) MAX_TX_PAYLOAD);
    return;
  }

  // Coalesce unsent commands with the same cmd_id in-place so slider drags never overflow the queue
  // or transmit stale intermediate setpoints, while preserving ordering across distinct commands.
  for (auto &queued : this->tx_queue_) {
    if (queued.cmd_id == cmd_id) {
      queued.payload_len = payload_len;
      std::memset(queued.payload, 0, sizeof(queued.payload));
      if (payload != nullptr && payload_len > 0) {
        std::memcpy(queued.payload, payload, payload_len);
      }
      return;
    }
  }

  if (this->tx_queue_.size() >= MAX_TX_QUEUE) {
    ESP_LOGW(TAG, "TX queue full, dropping oldest command 0x%06X", (unsigned) this->tx_queue_.front().cmd_id);
    this->tx_queue_.pop_front();
  }
  TxCommand cmd{};
  cmd.cmd_id = cmd_id;
  cmd.payload_len = payload_len;
  if (payload != nullptr && payload_len > 0) {
    std::memcpy(cmd.payload, payload, payload_len);
  }
  this->tx_queue_.push_back(cmd);
}

void Levoit::send_frame_(uint8_t pkt_type, uint8_t seq, uint32_t cmd_id, const uint8_t *payload, uint8_t payload_len) {
  uint8_t frame[9 + MAX_TX_PAYLOAD];
  const size_t total_len = 9 + static_cast<size_t>(payload_len);
  frame[0] = FRAME_START;
  frame[1] = pkt_type;
  frame[2] = seq;
  frame[3] = static_cast<uint8_t>(payload_len + 3);
  frame[4] = 0x00;
  frame[5] = 0x00;
  frame[6] = static_cast<uint8_t>((cmd_id >> 16) & 0xFF);
  frame[7] = static_cast<uint8_t>((cmd_id >> 8) & 0xFF);
  frame[8] = static_cast<uint8_t>(cmd_id & 0xFF);
  if (payload != nullptr && payload_len > 0) {
    std::memcpy(frame + 9, payload, payload_len);
  }

  uint8_t checksum = 0xFF;
  for (size_t i = 0; i < total_len; i++) {
    if (i != 5) {
      checksum -= frame[i];
    }
  }
  frame[5] = checksum;

  this->write_array(frame, total_len);
#if ESPHOME_LOG_LEVEL >= ESPHOME_LOG_LEVEL_VERBOSE
  {
    char hex_buf[format_hex_pretty_size(9 + MAX_TX_PAYLOAD) + 1];
    ESP_LOGV(TAG, "TX %s seq=0x%02X cmd=%06X: %s",
             pkt_type == PKT_ACK ? "ACK" : "CMD", seq, (unsigned) cmd_id,
             format_hex_pretty_to(hex_buf, frame, total_len, '.'));
  }
#endif
}

void Levoit::send_ack_(uint32_t cmd_id, uint8_t rx_seq) {
  const uint8_t ack_payload[1] = {0x00};
  this->send_frame_(PKT_ACK, rx_seq, cmd_id, ack_payload, sizeof(ack_payload));
}

void Levoit::process_tx_(uint32_t now) {
  if (this->tx_in_flight_) {
    if ((now - this->tx_sent_ms_) >= this->command_timeout_ms_) {
      if (this->current_tx_.attempts < MAX_TX_RETRIES) {
        this->current_tx_.attempts++;
        this->tx_seq_++;
        this->in_flight_seq_ = this->tx_seq_;
        this->tx_sent_ms_ = now;
        ESP_LOGW(TAG, "ACK timeout for cmd %06X, retry %u/%u", (unsigned) this->current_tx_.cmd_id,
                 this->current_tx_.attempts, MAX_TX_RETRIES);
        this->send_frame_(PKT_SEND, this->in_flight_seq_, this->current_tx_.cmd_id, this->current_tx_.payload,
                          this->current_tx_.payload_len);
      } else {
        ESP_LOGW(TAG, "Giving up on cmd %06X after %u attempts", (unsigned) this->current_tx_.cmd_id, MAX_TX_RETRIES);
        this->tx_in_flight_ = false;
        this->last_tx_complete_ms_ = now;
      }
    }
    return;
  }

  if (this->tx_queue_.empty()) {
    return;
  }

  if (this->last_tx_complete_ms_ != 0 && (now - this->last_tx_complete_ms_) < this->command_delay_ms_) {
    return;
  }

  this->current_tx_ = this->tx_queue_.front();
  this->tx_queue_.pop_front();
  this->current_tx_.attempts = 1;
  this->tx_seq_++;
  this->in_flight_seq_ = this->tx_seq_;
  this->tx_in_flight_ = true;
  this->tx_sent_ms_ = now;
  this->send_frame_(PKT_SEND, this->in_flight_seq_, this->current_tx_.cmd_id, this->current_tx_.payload,
                    this->current_tx_.payload_len);
}

// --- RX framing & decoding ---

void Levoit::process_rx_() {
  const uint32_t now = millis();
  if (this->rx_pos_ > 0 && (now - this->last_rx_byte_ms_) >= RX_INTERBYTE_TIMEOUT_MS) {
    ESP_LOGV(TAG, "RX frame timeout after %u bytes, resetting buffer", (unsigned) this->rx_pos_);
    this->rx_pos_ = 0;
  }

  uint8_t c;
  while (this->available() && this->read_byte(&c)) {
    this->process_rx_byte_(c, now);
  }
}

void Levoit::process_rx_byte_(uint8_t byte, uint32_t now) {
  this->last_rx_byte_ms_ = now;

  if (this->rx_pos_ == 0) {
    if (byte == FRAME_START) {
      this->rx_buf_[this->rx_pos_++] = byte;
    }
    return;
  }

  if (this->rx_pos_ == 1) {
    if (byte == PKT_ACK || byte == PKT_SEND || byte == PKT_ERROR) {
      this->rx_buf_[this->rx_pos_++] = byte;
    } else if (byte == FRAME_START) {
      this->rx_buf_[0] = FRAME_START;
      this->rx_pos_ = 1;
    } else {
      this->rx_pos_ = 0;
    }
    return;
  }

  if (this->rx_pos_ == 2) {
    this->rx_buf_[this->rx_pos_++] = byte;  // sequence number
    return;
  }

  if (this->rx_pos_ == 3) {
    // Length includes 3-byte cmd_id + payload; guard against underflow and buffer overflow
    if (byte < 3 || byte > MAX_FRAME_PAYLOAD) {
      ESP_LOGW(TAG, "Invalid RX length byte %u, resyncing", byte);
      this->rx_pos_ = (byte == FRAME_START) ? 1 : 0;
      if (this->rx_pos_ == 1) {
        this->rx_buf_[0] = FRAME_START;
      }
      return;
    }
    this->rx_buf_[this->rx_pos_++] = byte;
    return;
  }

  if (this->rx_pos_ == 4) {
    if (byte != 0x00) {
      this->rx_pos_ = (byte == FRAME_START) ? 1 : 0;
      if (this->rx_pos_ == 1) {
        this->rx_buf_[0] = FRAME_START;
      }
      return;
    }
    this->rx_buf_[this->rx_pos_++] = byte;
    return;
  }

  // Bytes 5 (checksum) through end of frame
  this->rx_buf_[this->rx_pos_++] = byte;
  const size_t expected_len = 6 + static_cast<size_t>(this->rx_buf_[3]);
  if (this->rx_pos_ < expected_len) {
    return;
  }

  // Complete frame received: validate checksum
  uint8_t calc_checksum = 0xFF;
  for (size_t i = 0; i < expected_len; i++) {
    if (i != 5) {
      calc_checksum -= this->rx_buf_[i];
    }
  }

  const uint8_t pkt_type = this->rx_buf_[1];
  const uint8_t rx_seq = this->rx_buf_[2];
  const uint8_t payload_len_with_cmd = this->rx_buf_[3];
  const uint8_t expected_checksum = this->rx_buf_[5];

  if (calc_checksum != expected_checksum) {
    ESP_LOGW(TAG, "Invalid RX checksum (got 0x%02X, expected 0x%02X), dropping frame", expected_checksum, calc_checksum);
    this->rx_pos_ = 0;
    return;
  }

  const uint32_t cmd_id = (static_cast<uint32_t>(this->rx_buf_[6]) << 16) |
                          (static_cast<uint32_t>(this->rx_buf_[7]) << 8) |
                          static_cast<uint32_t>(this->rx_buf_[8]);
  const uint8_t *payload = this->rx_buf_ + 9;
  const size_t payload_len = static_cast<size_t>(payload_len_with_cmd) - 3;

  // Reset buffer before dispatching so any nested logging/state is clean
  this->rx_pos_ = 0;
  this->handle_frame_(pkt_type, rx_seq, cmd_id, payload, payload_len);
}

void Levoit::handle_frame_(uint8_t pkt_type, uint8_t seq, uint32_t cmd_id, const uint8_t *payload, size_t payload_len) {
  const uint32_t now = millis();

  if (pkt_type == PKT_SEND) {
    // Echo the MCU's exact sequence number immediately
    this->send_ack_(cmd_id, seq);
  } else if (pkt_type == PKT_ACK || pkt_type == PKT_ERROR) {
    // Core 400S MCU echoes both our tx_seq and the 3-byte cmd_id; require both to reject stale retry ACKs
    if (this->tx_in_flight_ && seq == this->in_flight_seq_ && cmd_id == this->current_tx_.cmd_id) {
      if (pkt_type == PKT_ERROR) {
        char hex_buf[format_hex_pretty_size(MAX_FRAME_PAYLOAD) + 1];
        ESP_LOGW(TAG, "MCU returned error (0x52) for cmd %06X (seq=0x%02X): %s", (unsigned) cmd_id, seq,
                 format_hex_pretty_to(hex_buf, payload, payload_len, '.'));
      } else {
        ESP_LOGV(TAG, "RX ACK seq=0x%02X cmd=%06X (%u bytes)", seq, (unsigned) cmd_id, (unsigned) payload_len);
      }
      this->tx_in_flight_ = false;
      this->last_tx_complete_ms_ = now;
    }
    if (pkt_type == PKT_ERROR) {
      return;
    }
  }

  // Handle payloads (both MCU pushes 0x22 and multi-byte 0x12 query responses; CMD_STATUS_ALT covers older Core MCUs)
  if (cmd_id == CMD_STATUS_PUSH || cmd_id == CMD_STATUS_REQUEST || cmd_id == CMD_STATUS_ALT) {
    if (payload_len >= MIN_STATUS_PAYLOAD_LEN) {
      this->handle_status_payload_(payload, payload_len);
    }
  } else if (cmd_id == CMD_TIMER_PUSH || cmd_id == CMD_TIMER_REQUEST) {
    if (payload_len >= 9) {
      this->handle_timer_payload_(payload, payload_len);
    }
  } else if (pkt_type == PKT_SEND && cmd_id == CMD_RESET_FILTER) {
    if (this->allow_panel_filter_reset_) {
      ESP_LOGI(TAG, "Filter reset triggered from purifier panel — resetting filter life");
      this->reset_filter_stats_();
    } else {
      ESP_LOGI(TAG, "Filter reset received from purifier panel (ignored by allow_panel_filter_reset: false)");
    }
  } else if (pkt_type == PKT_SEND) {
#if ESPHOME_LOG_LEVEL >= ESPHOME_LOG_LEVEL_VERBOSE
    char hex_buf[format_hex_pretty_size(MAX_FRAME_PAYLOAD) + 1];
    ESP_LOGV(TAG, "Unhandled MCU cmd %06X (%u bytes): %s", (unsigned) cmd_id, (unsigned) payload_len,
             format_hex_pretty_to(hex_buf, payload, payload_len, '.'));
#endif
  }
}

void Levoit::handle_status_payload_(const uint8_t *payload, size_t len) {
#if ESPHOME_LOG_LEVEL >= ESPHOME_LOG_LEVEL_VERBOSE
  {
    char hex_buf[format_hex_pretty_size(MAX_FRAME_PAYLOAD) + 1];
    ESP_LOGV(TAG, "Status (%u bytes): %s", (unsigned) len, format_hex_pretty_to(hex_buf, payload, len, '.'));
  }
#endif

  this->last_status_rx_ms_ = millis();
#ifdef USE_BINARY_SENSOR
  if (this->mcu_connected_bs_ != nullptr && (!this->has_published_mcu_connected_ || !this->last_published_mcu_connected_)) {
    this->has_published_mcu_connected_ = true;
    this->last_published_mcu_connected_ = true;
    this->mcu_connected_bs_->publish_state(true);
  }
#endif

  Core400SStatus next{};
  next.mcu_patch = payload[IDX_MCU_PATCH];
  next.mcu_minor = payload[IDX_MCU_MINOR];
  next.mcu_major = payload[IDX_MCU_MAJOR];
  next.power = payload[IDX_POWER] != 0;

  switch (payload[IDX_FAN_MODE]) {
    case 0x00:
      next.fan_mode = FanMode::MANUAL;
      break;
    case 0x01:
      next.fan_mode = FanMode::SLEEP;
      break;
    case 0x02:
      next.fan_mode = FanMode::AUTO;
      break;
    default:
      next.fan_mode = this->has_status_ ? this->status_.fan_mode : FanMode::MANUAL;
      ESP_LOGW(TAG, "Unknown fan mode byte: 0x%02X", payload[IDX_FAN_MODE]);
      break;
  }

  // IDX_ACTUAL_SPEED (6): actual running speed (0 = off/sleep/idle, 1..4 = low..turbo, 0xFF = off)
  // IDX_MANUAL_SPEED (7): remembered manual speed (1..4)
  next.actual_fan_speed = (next.power && payload[IDX_ACTUAL_SPEED] <= 4) ? payload[IDX_ACTUAL_SPEED] : 0;
  next.manual_fan_speed =
      (payload[IDX_MANUAL_SPEED] >= 1 && payload[IDX_MANUAL_SPEED] <= 4) ? payload[IDX_MANUAL_SPEED] : 1;
  next.display_lit = payload[IDX_DISPLAY_LIT] != 0;
  next.display_on = payload[IDX_DISPLAY_ON] != 0;
  next.filter_led = payload[IDX_FILTER_LED] != 0;
  next.air_quality = payload[IDX_AIR_QUALITY];
  next.pm25_raw =
      static_cast<uint16_t>((static_cast<uint16_t>(payload[IDX_PM25_HI]) << 8) | payload[IDX_PM25_LO]);
  next.display_lock = payload[IDX_DISPLAY_LOCK] != 0;

  switch (payload[IDX_AUTO_MODE]) {
    case 0x00:
      next.auto_mode = AutoMode::DEFAULT;
      break;
    case 0x01:
      next.auto_mode = AutoMode::QUIET;
      break;
    case 0x02:
      next.auto_mode = AutoMode::EFFICIENT;
      break;
    default:
      next.auto_mode = this->has_status_ ? this->status_.auto_mode : AutoMode::DEFAULT;
      ESP_LOGW(TAG, "Unknown auto mode byte: 0x%02X", payload[IDX_AUTO_MODE]);
      break;
  }

  next.room_size_raw =
      static_cast<uint16_t>((static_cast<uint16_t>(payload[IDX_ROOM_SIZE_HI]) << 8) | payload[IDX_ROOM_SIZE_LO]);
  next.sensor_error = payload[IDX_SENSOR_ERROR];

  const bool first = !this->has_status_;
  const Core400SStatus prev = this->status_;
  this->status_ = next;
  this->has_status_ = true;

  // --- MCU Firmware Version ---
#ifdef USE_TEXT_SENSOR
  if (this->mcu_version_ts_ != nullptr &&
      (!this->has_published_mcu_version_ || prev.mcu_major != next.mcu_major || prev.mcu_minor != next.mcu_minor ||
       prev.mcu_patch != next.mcu_patch)) {
    char ver_buf[16];
    std::snprintf(ver_buf, sizeof(ver_buf), "%u.%u.%u", next.mcu_major, next.mcu_minor, next.mcu_patch);
    this->mcu_version_ts_->publish_state(ver_buf);
    this->has_published_mcu_version_ = true;
  }
#endif

  // --- PM2.5, AQI, Sensor Active & Sensor Error ---
  const bool pm25_valid = (next.pm25_raw <= 1000);
#ifdef USE_BINARY_SENSOR
  if (this->pm25_active_bs_ != nullptr &&
      (!this->has_published_pm25_active_ || this->last_published_pm25_active_ != pm25_valid)) {
    this->pm25_active_bs_->publish_state(pm25_valid);
    this->has_published_pm25_active_ = true;
    this->last_published_pm25_active_ = pm25_valid;
  }
  const bool has_error = (next.sensor_error != 0);
  if (this->pm25_error_bs_ != nullptr &&
      (!this->has_published_pm25_error_ || this->last_published_pm25_error_ != has_error)) {
    this->pm25_error_bs_->publish_state(has_error);
    this->has_published_pm25_error_ = true;
    this->last_published_pm25_error_ = has_error;
  }
  if (this->filter_led_bs_ != nullptr &&
      (!this->has_published_filter_led_ || this->last_published_filter_led_ != next.filter_led)) {
    this->filter_led_bs_->publish_state(next.filter_led);
    this->has_published_filter_led_ = true;
    this->last_published_filter_led_ = next.filter_led;
  }
  if (this->display_lit_bs_ != nullptr &&
      (!this->has_published_display_lit_ || this->last_published_display_lit_ != next.display_lit)) {
    this->display_lit_bs_->publish_state(next.display_lit);
    this->has_published_display_lit_ = true;
    this->last_published_display_lit_ = next.display_lit;
  }
#endif

#ifdef USE_TEXT_SENSOR
  if (this->air_quality_text_ts_ != nullptr) {
    if (pm25_valid || !this->has_published_aqi_text_) {
      if (!this->has_published_aqi_text_ || next.air_quality != this->last_published_aqi_text_) {
        const char *label = "Unknown";
        switch (next.air_quality) {
          case 1:
            label = "Very Good";
            break;
          case 2:
            label = "Good";
            break;
          case 3:
            label = "Moderate";
            break;
          case 4:
            label = "Bad";
            break;
          default:
            break;
        }
        this->last_published_aqi_text_ = next.air_quality;
        this->has_published_aqi_text_ = true;
        this->air_quality_text_ts_->publish_state(label);
      }
    }
  }
#endif

#ifdef USE_SENSOR
  if (this->pm25_sensor_ != nullptr) {
    if (pm25_valid) {
      if (!this->has_valid_pm25_ || this->pm25_published_nan_ || next.pm25_raw != this->last_valid_pm25_) {
        this->last_valid_pm25_ = next.pm25_raw;
        this->has_valid_pm25_ = true;
        this->pm25_published_nan_ = false;
        this->pm25_sensor_->publish_state(static_cast<float>(next.pm25_raw));
      }
    } else if (!this->pm25_hold_on_standby_) {
      if (!this->pm25_published_nan_) {
        this->pm25_published_nan_ = true;
        this->pm25_sensor_->publish_state(NAN);
      }
    }
  }

  // Publish AQI when PM2.5 sensor is active, or once on initial boot packet so it isn't unknown
  if (this->air_quality_sensor_ != nullptr) {
    if (pm25_valid || !this->has_published_aqi_) {
      if (!this->has_published_aqi_ || next.air_quality != this->last_published_aqi_) {
        this->last_published_aqi_ = next.air_quality;
        this->has_published_aqi_ = true;
        this->air_quality_sensor_->publish_state(static_cast<float>(next.air_quality));
      }
    }
  }

#endif

  // --- Switches ---
#ifdef USE_SWITCH
  if (this->power_switch_ != nullptr && (first || prev.power != next.power)) {
    this->power_switch_->publish_state(next.power);
  }
  if (this->display_on_switch_ != nullptr && (first || prev.display_on != next.display_on)) {
    this->display_on_switch_->publish_state(next.display_on);
  }
  if (this->display_lock_switch_ != nullptr && (first || prev.display_lock != next.display_lock)) {
    this->display_lock_switch_->publish_state(next.display_lock);
  }
#endif

  // --- Selects ---
#ifdef USE_SELECT
  if (this->fan_mode_select_ != nullptr && (first || prev.fan_mode != next.fan_mode)) {
    this->fan_mode_select_->publish_fan_mode(next.fan_mode);
  }
  if (this->auto_mode_select_ != nullptr && (first || prev.auto_mode != next.auto_mode)) {
    this->auto_mode_select_->publish_auto_mode(next.auto_mode);
  }
#endif

  // --- Room Size Number ---
  if (next.room_size_raw > 0) {
    this->cached_room_size_raw_ = next.room_size_raw;
#ifdef USE_NUMBER
    if (this->room_size_number_ != nullptr &&
        (!this->has_published_room_size_ || next.room_size_raw != this->last_published_room_size_raw_)) {
      this->last_published_room_size_raw_ = next.room_size_raw;
      this->has_published_room_size_ = true;
      this->room_size_number_->publish_state(decode_room_size_m2(next.room_size_raw));
    }
#endif
  }
#ifdef USE_NUMBER
  else if (this->room_size_number_ != nullptr && !this->has_published_room_size_) {
    // MCU reports 0x0000 when not in Efficient mode; publish cached default once
    this->last_published_room_size_raw_ = this->cached_room_size_raw_;
    this->has_published_room_size_ = true;
    this->room_size_number_->publish_state(decode_room_size_m2(this->cached_room_size_raw_));
  }
#endif

  // --- Fan Speed Number (0 = off, otherwise current running speed) ---
#ifdef USE_NUMBER
  if (this->fan_speed_number_ != nullptr) {
    const float speed = next.power ? static_cast<float>(next.actual_fan_speed) : 0.0f;
    if (!this->has_published_fan_speed_number_ || speed != this->last_published_fan_speed_number_) {
      this->last_published_fan_speed_number_ = speed;
      this->has_published_fan_speed_number_ = true;
      this->fan_speed_number_->publish_state(speed);
    }
  }
#endif

  // --- Fan Entity ---
#ifdef USE_FAN
  if (this->fan_ != nullptr) {
    this->fan_->sync_from_status(next);
  }
#endif

  // If unit just powered off while a timer was running, re-query timer so remaining drops to 0
  if (!first && prev.power && !next.power && this->timer_remaining_sec_ > 0) {
    this->request_timer_status();
  }
}

void Levoit::handle_timer_payload_(const uint8_t *payload, size_t len) {
#if ESPHOME_LOG_LEVEL >= ESPHOME_LOG_LEVEL_VERBOSE
  {
    char hex_buf[format_hex_pretty_size(MAX_FRAME_PAYLOAD) + 1];
    ESP_LOGV(TAG, "Timer (%u bytes): %s", (unsigned) len, format_hex_pretty_to(hex_buf, payload, len, '.'));
  }
#endif

  const uint32_t remaining_sec = static_cast<uint32_t>(payload[1]) | (static_cast<uint32_t>(payload[2]) << 8) |
                                 (static_cast<uint32_t>(payload[3]) << 16) | (static_cast<uint32_t>(payload[4]) << 24);
  const uint32_t initial_sec = static_cast<uint32_t>(payload[5]) | (static_cast<uint32_t>(payload[6]) << 8) |
                               (static_cast<uint32_t>(payload[7]) << 16) | (static_cast<uint32_t>(payload[8]) << 24);

  this->timer_remaining_sec_ = remaining_sec;
  const uint16_t remaining_min = (remaining_sec == 0) ? 0 : static_cast<uint16_t>((remaining_sec + 59) / 60);
  const uint16_t initial_min = static_cast<uint16_t>((initial_sec + 30) / 60);

#ifdef USE_SENSOR
  if (this->timer_remaining_sensor_ != nullptr &&
      (!this->has_published_timer_ || remaining_min != this->last_published_timer_rem_min_)) {
    this->last_published_timer_rem_min_ = remaining_min;
    this->timer_remaining_sensor_->publish_state(static_cast<float>(remaining_min));
  }
#endif

#ifdef USE_NUMBER
  // timer_number_ holds the configured setpoint (initial_min) so UI sliders/steppers stay stable while
  // timer_remaining_sensor_ publishes the live minute-by-minute countdown; drops to 0 when canceled/expired.
  if (this->timer_number_ != nullptr &&
      (!this->has_published_timer_ || initial_min != this->last_published_timer_init_min_)) {
    this->last_published_timer_init_min_ = initial_min;
    this->timer_number_->publish_state(static_cast<float>(initial_min));
  }
#else
  (void) initial_min;
#endif

  this->has_published_timer_ = true;
}

// --- Maintenance helpers ---

void Levoit::update_wifi_led_(uint32_t now) {
  if ((now - this->last_wifi_check_ms_) < 1000) {
    return;
  }
  this->last_wifi_check_ms_ = now;

  const bool net_connected = network::is_connected();
  bool client_connected = false;
#if defined(USE_API)
  client_connected = net_connected && api::global_api_server != nullptr && api::global_api_server->is_connected();
#elif defined(USE_MQTT)
  client_connected = net_connected && mqtt::global_mqtt_client != nullptr && mqtt::global_mqtt_client->is_connected();
#endif

  WifiLedMode desired = WifiLedMode::OFF;
  if (net_connected && client_connected) {
    desired = WifiLedMode::SOLID;
  } else if (net_connected) {
    desired = WifiLedMode::BLINK;
  }

  const bool periodic_resync =
      (this->last_wifi_led_send_ms_ != 0) && ((now - this->last_wifi_led_send_ms_) >= WIFI_LED_RESYNC_INTERVAL_MS);
  if (desired == this->wifi_led_mode_ && !periodic_resync) {
    return;
  }
  this->wifi_led_mode_ = desired;
  this->last_wifi_led_send_ms_ = now;

  if (desired == WifiLedMode::SOLID) {
    const uint8_t payload[7] = {0x00, 0x01, 0x7D, 0x00, 0x7D, 0x00, 0x00};
    this->enqueue_command_(CMD_SET_WIFI_LED, payload, sizeof(payload));
  } else if (desired == WifiLedMode::BLINK) {
    const uint8_t payload[7] = {0x00, 0x02, 0xF4, 0x01, 0xF4, 0x01, 0x00};
    this->enqueue_command_(CMD_SET_WIFI_LED, payload, sizeof(payload));
  } else {
    const uint8_t payload[7] = {0x00, 0x00, 0xF4, 0x01, 0xF4, 0x01, 0x00};
    this->enqueue_command_(CMD_SET_WIFI_LED, payload, sizeof(payload));
  }
}

void Levoit::update_polling_(uint32_t now) {
  // Send one initial status + timer query shortly after boot
  if (!this->initial_poll_sent_ && (now - this->boot_ms_) >= 500) {
    this->initial_poll_sent_ = true;
    this->last_status_poll_ms_ = now;
    this->last_timer_poll_ms_ = now;
    this->request_status();
    bool has_timer_entity = false;
#ifdef USE_NUMBER
    if (this->timer_number_ != nullptr) {
      has_timer_entity = true;
    }
#endif
#ifdef USE_SENSOR
    if (this->timer_remaining_sensor_ != nullptr) {
      has_timer_entity = true;
    }
#endif
    if (has_timer_entity) {
      this->request_timer_status();
    }
    return;
  }

  if (this->status_poll_seconds_ > 0 && (now - this->last_status_poll_ms_) >= (this->status_poll_seconds_ * 1000UL)) {
    this->last_status_poll_ms_ = now;
    this->last_fallback_poll_ms_ = now;
    this->request_status();
  } else if (!this->has_status_ && (now - this->boot_ms_) >= 5000UL &&
             (now - this->last_fallback_poll_ms_) >= 15000UL) {
    // Self-heal if the initial boot status query was missed
    ESP_LOGD(TAG, "Initial status not yet received, re-requesting MCU status");
    this->last_fallback_poll_ms_ = now;
    this->request_status();
  } else if (this->has_status_ && (now - this->last_status_rx_ms_) >= STATUS_STALE_TIMEOUT_MS &&
             (now - this->last_fallback_poll_ms_) >= 30000UL) {
    // Core 400S MCU normally pushes at least every 60 s in standby; poll only if silent >90 s
    ESP_LOGD(TAG, "No MCU status frame for >90 s, sending fallback status request");
    this->last_fallback_poll_ms_ = now;
    this->request_status();
  }

#ifdef USE_BINARY_SENSOR
  if (this->mcu_connected_bs_ != nullptr) {
    const bool mcu_online = this->has_status_ && ((now - this->last_status_rx_ms_) < MCU_OFFLINE_TIMEOUT_MS);
    if (!this->has_published_mcu_connected_ && !this->has_status_ && (now - this->boot_ms_) >= 15000UL) {
      this->has_published_mcu_connected_ = true;
      this->last_published_mcu_connected_ = false;
      this->mcu_connected_bs_->publish_state(false);
    } else if (this->has_published_mcu_connected_ && this->last_published_mcu_connected_ != mcu_online) {
      this->last_published_mcu_connected_ = mcu_online;
      this->mcu_connected_bs_->publish_state(mcu_online);
    }
  }
#endif

  // While a hardware off-timer is counting down, poll remaining time every 60 s
  if (this->timer_remaining_sec_ > 0 && (now - this->last_timer_poll_ms_) >= 60000UL) {
    this->last_timer_poll_ms_ = now;
    this->request_timer_status();
  }
}

// --- Stock-style Core 400S filter life tracking (NVS persisted) ---

// Core 400S dust loss per minute (added as rate/6 every 10 s), rows = running fan level 0..4 (Sleep, 1..4),
// columns = PM2.5 brackets {<=10, 11..50, 51..100, 101..150, >150} ug/m3 (1x, 3x, 7.5x, 12.5x, 20x multipliers).
static constexpr uint16_t CORE400S_FILTER_LOSS_TABLE[5][5] = {
    {120, 360, 900, 1500, 2400},    // Level 0 (Sleep / Auto idle)
    {190, 570, 1425, 2375, 3800},   // Level 1 (Low)
    {310, 930, 2325, 3875, 6200},   // Level 2 (Medium)
    {490, 1470, 3675, 6125, 9800},  // Level 3 (High)
    {740, 2220, 5550, 9250, 14800}, // Level 4 (Turbo)
};
static constexpr uint16_t FILTER_PM25_BRACKETS[4] = {10, 50, 100, 150};
static constexpr uint32_t FILTER_REFERENCE_LOSS_RATE = 900;
static constexpr uint32_t FILTER_DUST_CAPACITY = 250000000UL;
static constexpr uint16_t FILTER_HIGH_PM25_THRESHOLD = 49;
static constexpr uint8_t FILTER_LOW_PERCENT_THRESHOLD = 10;

static uint8_t filter_calc_percent(uint32_t used, uint32_t limit) {
  if (limit == 0 || used >= limit) {
    return 0;
  }
  const uint64_t remaining = static_cast<uint64_t>(limit - used);
  const uint32_t pct = static_cast<uint32_t>((remaining * 100ULL) / limit);
  return pct <= 99 ? static_cast<uint8_t>(pct + 1) : 100;
}

void Levoit::init_filter_tracking_() {
  this->filter_pref_ =
      global_preferences->make_preference<FilterPersistState>(fnv1_hash("levoit_core400s_filter"), true);
  FilterPersistState saved{};
  if (this->filter_pref_.load(&saved)) {
    this->filter_use_minutes_ = saved.use_minutes;
    this->filter_dust_ = saved.dust;
    ESP_LOGD(TAG, "Loaded filter state from flash: %u min (%.1f h), dust=%u, life=%u%%",
             (unsigned) this->filter_use_minutes_, this->filter_use_minutes_ / 60.0f, (unsigned) this->filter_dust_,
             (unsigned) this->calc_filter_life_percent_());
  } else {
    this->filter_use_minutes_ = this->filter_initial_runtime_min_;
    // Scale initial dust proportionally if an initial runtime was provided
    if (this->filter_initial_runtime_min_ > 0 && this->filter_max_lifetime_min_ > 0) {
      const uint64_t scaled = (static_cast<uint64_t>(this->filter_initial_runtime_min_) * FILTER_DUST_CAPACITY) /
                              this->filter_max_lifetime_min_;
      this->filter_dust_ = scaled > FILTER_DUST_CAPACITY ? FILTER_DUST_CAPACITY : static_cast<uint32_t>(scaled);
    } else {
      this->filter_dust_ = 0;
    }
    this->save_filter_state_();
  }
  this->publish_filter_state_();
}

uint8_t Levoit::calc_filter_life_percent_() const {
  const uint8_t min_pct = filter_calc_percent(this->filter_use_minutes_, this->filter_min_lifetime_min_);
  const uint8_t max_pct = filter_calc_percent(this->filter_use_minutes_, this->filter_max_lifetime_min_);
  const uint8_t dust_pct = filter_calc_percent(this->filter_dust_, FILTER_DUST_CAPACITY);
  if (dust_pct < min_pct) {
    return min_pct;
  }
  return dust_pct > max_pct ? max_pct : dust_pct;
}

void Levoit::save_filter_state_() {
  FilterPersistState state{this->filter_use_minutes_, this->filter_dust_};
  this->filter_pref_.save(&state);
}

void Levoit::reset_filter_stats_() {
  ESP_LOGI(TAG, "Resetting filter life to 100%% (0.0 h)");
  this->filter_use_minutes_ = 0;
  this->filter_dust_ = 0;
  this->filter_ticks_10s_ = 0;
  this->filter_high_pm_minutes_ = -1;
  this->filter_use_ref_rate_ = false;
  this->filter_led_sync_attempted_ = false;
  this->save_filter_state_();
  this->publish_filter_state_();
  if (this->has_status_ && this->status_.filter_led) {
    this->set_filter_led_(false);
  }
}

void Levoit::publish_filter_state_() {
  const uint8_t life_pct = this->calc_filter_life_percent_();
#ifdef USE_SENSOR
  if (this->filter_life_sensor_ != nullptr && life_pct != this->last_published_filter_life_) {
    this->last_published_filter_life_ = life_pct;
    this->filter_life_sensor_->publish_state(static_cast<float>(life_pct));
  }
  if (this->filter_runtime_sensor_ != nullptr && this->filter_use_minutes_ != this->last_published_filter_minutes_) {
    this->last_published_filter_minutes_ = this->filter_use_minutes_;
    this->filter_runtime_sensor_->publish_state(this->filter_use_minutes_ / 60.0f);
  }
#endif
#ifdef USE_BINARY_SENSOR
  const bool is_low = (life_pct <= FILTER_LOW_PERCENT_THRESHOLD);
  if (this->filter_low_bs_ != nullptr &&
      (!this->has_published_filter_low_ || this->last_published_filter_low_ != is_low)) {
    this->has_published_filter_low_ = true;
    this->last_published_filter_low_ = is_low;
    this->filter_low_bs_->publish_state(is_low);
  }
#endif
}

void Levoit::update_filter_tracking_(uint32_t now) {
  if ((now - this->last_filter_tick_ms_) < 10000UL) {
    return;
  }
  this->last_filter_tick_ms_ += 10000UL;
  // Guard against large time jumps (e.g. if loop stalled)
  if ((now - this->last_filter_tick_ms_) >= 10000UL) {
    this->last_filter_tick_ms_ = now;
  }

  if (!this->has_status_) {
    return;
  }

  const bool power = this->status_.power;
  const uint16_t pm25 = this->has_valid_pm25_ ? (this->last_valid_pm25_ > 999 ? 999 : this->last_valid_pm25_) : 0;

  if (power && !this->filter_was_powered_ && pm25 > FILTER_HIGH_PM25_THRESHOLD) {
    this->filter_high_pm_minutes_ = 0;
  } else if (!power) {
    this->filter_use_ref_rate_ = false;
    this->filter_high_pm_minutes_ = -1;
  }
  this->filter_was_powered_ = power;

  if (power) {
    uint8_t pm_col = 0;
    while (pm_col < 4 && pm25 > FILTER_PM25_BRACKETS[pm_col]) {
      pm_col++;
    }
    const uint8_t fan_row = this->status_.actual_fan_speed > 4 ? 4 : this->status_.actual_fan_speed;
    const uint32_t loss_per_min =
        this->filter_use_ref_rate_ ? FILTER_REFERENCE_LOSS_RATE : CORE400S_FILTER_LOSS_TABLE[fan_row][pm_col];
    const uint32_t delta = loss_per_min / 6UL;
    if (this->filter_dust_ + delta >= FILTER_DUST_CAPACITY) {
      this->filter_dust_ = FILTER_DUST_CAPACITY;
    } else {
      this->filter_dust_ += delta;
    }

    if (++this->filter_ticks_10s_ >= 6) {
      this->filter_ticks_10s_ = 0;
      // 30 consecutive minutes of PM2.5 >= 50 switches to reference rate (stock purify-cycle guard)
      if (pm25 > FILTER_HIGH_PM25_THRESHOLD) {
        this->filter_use_ref_rate_ = (++this->filter_high_pm_minutes_ > 29);
      } else {
        this->filter_use_ref_rate_ = false;
        this->filter_high_pm_minutes_ = -1;
      }
      const uint8_t prev_pct = this->calc_filter_life_percent_();
      this->filter_use_minutes_++;
      const uint8_t new_pct = this->calc_filter_life_percent_();
      if ((this->filter_use_minutes_ % 15UL == 0) || new_pct != prev_pct) {
        this->save_filter_state_();
      }
      this->publish_filter_state_();
    }
  }

  // Sync panel Check Filter LED only when desired state differs from MCU-reported payload[10]
  const bool desired_led = (this->calc_filter_life_percent_() == 0);
  if (desired_led != this->status_.filter_led &&
      (!this->filter_led_sync_attempted_ || desired_led != this->filter_led_last_desired_)) {
    ESP_LOGI(TAG, "Syncing panel Check Filter LED -> %s", ONOFF(desired_led));
    this->set_filter_led_(desired_led);
    this->filter_led_sync_attempted_ = true;
    this->filter_led_last_desired_ = desired_led;
  }
}

}  // namespace levoit
}  // namespace esphome
