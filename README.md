# esphome-levoit-air-purifier — Core 400S

![Target](https://img.shields.io/badge/Appliance-Levoit_Core_400S-00b4d8?style=flat-square)
![Silicon](https://img.shields.io/badge/SoC-ESP32--SOLO--1_(Unicore)-ff6b35?style=flat-square)
![ESPHome](https://img.shields.io/badge/ESPHome-2026.11%2B-2ec4b6?style=flat-square)
![Framework](https://img.shields.io/badge/Framework-ESP--IDF_5.5%2B-ffd166?style=flat-square)
![Author](https://img.shields.io/badge/Engineered_by-Antigravity-7b2cbf?style=flat-square)

Local ESPHome firmware driver for the **Levoit Core 400S** air purifier — no VeSync cloud required.

> **Authorship:** Rewritten from scratch by **Antigravity** (Google DeepMind), directed and live-tested on Core 400S hardware (MCU FW `1.1.7`) by [@SeveranExp](https://github.com/SeveranExp). Originally forked from [@acvigue/esphome-levoit-air-purifier](https://github.com/acvigue/esphome-levoit-air-purifier), stripped down and rebuilt specifically around the Core 400S.

---

## Hardware Layout

The Wi-Fi module inside the Core 400S doesn't drive the motor, LEDs, or dust sensor directly — it talks to Levoit's main control MCU over a 115200-baud UART link:

```text
┌─────────────────────────────────────────────────────────────────────────┐
│                       LEVOIT CORE 400S LOGIC PCB                        │
│                                                                         │
│  ┌───────────────────────┐                 ┌─────────────────────────┐  │
│  │     ESP32-SOLO-1      │  UART2 115200   │    Main Control MCU     │  │
│  │  Single-Core / 4 MB   │    8N1 (3.3V)   │       (FW 1.1.7)        │  │
│  │                       │  GPIO17 (TX) ──►│ RX  ──► BLDC Fan (0..4) │  │
│  │  ESPHome + ESP-IDF    │  GPIO16 (RX) ◄──│ TX  ──► Touch & LEDs    │  │
│  │  NVS Filter Tracker   │                 │     ◄─► Laser PM2.5     │  │
│  └───────────────────────┘                 └─────────────────────────┘  │
└─────────────────────────────────────────────────────────────────────────┘
```

---

## What's Different in This Fork

- **Single-threaded `loop()` driver:** Replaces upstream's 4 FreeRTOS tasks and mutexes with a non-blocking state machine on ESPHome's main loop (~14 KB RAM saved, thread-safe `publish_state()`, command coalescing for smooth slider drags, and automatic staleness recovery).
- **Clean standby PM2.5 readings:** When powered off, the Core 400S MCU shuts down the laser diode to save its lifespan and wakes it roughly every 15 minutes for a quick ~9 s sample (`0xFFFE` warmup → reading → `0xFFFF` sleep). Instead of spamming `NaN` every minute or spiking to `65534`, this driver holds the last valid reading and exposes a `PM2.5 Sensor Active` indicator.
- **Natural `fan` behavior (ESPHome 2026.5+ ready):** Turning the purifier on resumes its previous mode (`Manual` / `Sleep` / `Auto`) instead of forcing Manual Speed 1.
- **Stock-style NVS filter life tracking:** The Core 400S MCU has no internal filter counter — stock firmware tracked it on the ESP32. This driver runs a 5-speed × PM2.5 dust/runtime model in ESP32 NVS flash (6–12 month window), drives the panel Check Filter LED at `0%`, and syncs resets both from ESPHome and from a 3-second physical button hold on the panel.
- **Full Core 400S feature set:** Verified Efficient Auto room-size scaling (`10..98 m²`), built-in hardware off-timer (`0..720 min`) with live countdown, human-readable Air Quality text, and sensor health diagnostics.

---

## Quick Start

See [sample-levoit-400s-configuration.yaml](sample-levoit-400s-configuration.yaml) for a complete configuration.

### Mandatory `esp32` & `uart` Setup

The stock PCB uses a **single-core `ESP32-SOLO-1`**. A standard dual-core `esp32dev` build will boot-loop without `CONFIG_FREERTOS_UNICORE: y`:

```yaml
esp32:
  board: esp32dev
  flash_size: 4MB
  framework:
    type: esp-idf
    advanced:
      flash_chip: generic          # Saves ~1.4 KB IRAM on ESPHome 2026.11+
    sdkconfig_options:
      CONFIG_FREERTOS_UNICORE: y   # Required for ESP32-SOLO-1

external_components:
  - source: github://SeveranExp/esphome-levoit-air-purifier
    components: [levoit]

uart:
  tx_pin: GPIO17
  rx_pin: GPIO16
  baud_rate: 115200
  rx_buffer_size: 256

levoit:
  id: levoit1
  model: core400s
  pm25_hold_on_standby: true
  allow_panel_filter_reset: true
  # filter_min_lifetime_hours: 4380   # 6 months (default)
  # filter_max_lifetime_hours: 8760   # 12 months (default)
  # filter_initial_runtime_hours: 0   # First-boot seed if carrying over an existing filter
```

---

## Available Entities

Every entity is optional — include only what you want exposed:

| Platform | Key | Values / Unit | Description |
|---|---|---|---|
| `fan` | *(platform)* | Speed `1..4`, Presets `Manual`, `Sleep`, `Auto` | Primary power, speed, and mode control (resumes previous mode on power-on). Note: fan `speed_level` cannot be `0` (ESPHome clamps it to 1); use the `fan_speed` number for `0` = off. |
| `sensor` | `pm_2_5` | `µg/m³` | Particulate concentration (holds last valid reading while laser sleeps in standby). |
| `text_sensor` | `air_quality_text` | `Very Good` / `Good` / `Moderate` / `Bad` | Human-readable air quality tier (held in standby). |
| `sensor` | `air_quality` | `1..4` | Numeric air quality tier (`1` = Very Good .. `4` = Bad). |
| `switch` | `display_on` | Bool | Top-panel LED setting (persists across Sleep and Off). |
| `switch` | `display_lock` | Bool | Top-panel child/pet touch lock. |
| `select` | `auto_mode` | `Default`, `Quiet`, `Efficient` | Auto mode profile. |
| `number` | `room_size` | `10..98 m²` | Room area for `Efficient` Auto mode (`raw_sec = round(m² × 20.3438)`). |
| `number` | `fan_speed` | `0..4` | **Fan speed stepper:** `0` = off, `1..4` = Low..Turbo (auto-switches to Manual). Always shows the current speed. |
| `sensor` | `filter_life` | `%` | NVS-persisted remaining filter life. |
| `sensor` | `filter_runtime` | `h` | Total powered-on hours on the current filter. |
| `binary_sensor` | `filter_low` | Problem | `ON` when `filter_life ≤ 10%`. |
| `button` | `filter_reset` | Action | Resets filter life to `100% / 0.0 h` and clears the panel Check Filter LED. |
| `number` | `timer` | `0..720 min` | Hardware auto-off timer setpoint (`0` cancels). |
| `sensor` | `timer_remaining` | `min` | Live countdown while the hardware off-timer is running. |
| `binary_sensor` | `pm25_sensor_active` | Running | `ON` while the laser sensor is actively sampling, `OFF` in standby/warmup. |
| `binary_sensor` | `pm25_sensor_error` | Problem | `ON` if the MCU reports a sensor fault. |
| `binary_sensor` | `display_lit` | Light | `ON` only when panel LEDs are physically lit right now (goes `OFF` in Sleep). |
| `binary_sensor` | `mcu_connected` | Connectivity | Diagnostic: goes `OFF` if internal ESP32↔MCU UART goes silent > 3 min. |
| `binary_sensor` | `filter_led` | Bool | Physical Check Filter LED state on the panel. |
| `text_sensor` | `mcu_version` | e.g. `1.1.7` | Main MCU firmware version. |
| `switch` | `power` | Bool | Optional standalone power switch (redundant with `fan`). |
| `select` | `fan_mode` | `Manual`, `Sleep`, `Auto` | Optional standalone mode select (redundant with `fan` presets). |

---

## openHAB Tips

If you use the **openHAB ESPHome binding**:
- **Set explicit Item `Unit` metadata:** openHAB defaults `Number:Time` items to seconds (`s`), which will convert a `60` stepper press into `60 s = 1 min`. Set **Metadata → Unit** to **`min`** on `Off Timer`, **`h`** on `Filter Runtime`, and **`m²`** on `Auto Mode Room Size` (`Number:Area`).
- **Sliders:** Set `releaseOnly: true` on `oh-slider` widgets so dragging sends one final command on release.
- **Fan speed as a 0..4 stepper:** use the `Fan Speed` **Number** entity (`fan_speed`, 0..4, step 1) — in MainUI it renders as a stepper with `0` = off, `1..4` = Low..Turbo, and it always shows the current speed. Do not use the fan's `speed_level` channel for off: ESPHome clamps fan speed to 1..4, so `0` sent there is ignored. Setting a speed while in Auto/Sleep automatically switches the unit to Manual first.

---

## Core 400S Protocol Cheat Sheet

Frame layout (`115200 8N1`): `[0xA5] [type: 0x22=send, 0x12=ack, 0x52=err] [seq] [len] [0x00] [checksum: 0xFF - sum] [cmd_id: 3B] [payload...]`

**19-byte status payload (`01 B0 40` push / `01 B1 40` query reply, offsets after 3-byte `cmd_id`):**
`[1..3]` MCU FW (`patch, minor, major`) · `[4]` Power · `[5]` Mode (`0`=Manual, `1`=Sleep, `2`=Auto) · `[6]` Actual running speed (`0..4`, `0xFF`=off) · `[7]` Remembered manual speed (`1..4`) · `[8]` Backlight lit (`0x00`/`0x64`) · `[9]` Display setting (`0`/`1`) · `[10]` Filter LED · `[11]` AQI (`1..4`) · `[12..13]` PM2.5 LE16 (`0xFFFE`=warmup, `0xFFFF`=standby) · `[14]` Child lock · `[15]` Auto mode (`0`=Default, `1`=Quiet, `2`=Efficient) · `[16..17]` Efficient cycle seconds LE16 · `[18]` Sensor error.

**Commands:** Power `01 00 A0` · Mode `01 E0 A5` · Manual speed `01 60 A2` · Auto profile `01 E6 A5` · Display `01 05 A1` · Lock `01 00 D1` · Wi-Fi LED `01 29 A1` · Filter LED `01 E2 A5` · Filter reset `01 E4 A5` · Timer set/query/push `01 64/65/66 A2`.

---

## Initial Serial Flash

1. Unplug the unit, remove the bottom cover and filter, open the housing, and unplug the logic board harness.
2. Wire a **3.3 V** USB-UART adapter to `TXD0`, `RXD0`, `IO0` (hold to `GND` at power-up for bootloader), `+3V3`, and `GND` (**never 5 V**).
3. Back up the stock 4 MB flash, then write ESPHome's factory image:
   ```bash
   esptool --port <PORT> read_flash 0x0 0x400000 core400s-stock-backup.bin
   esphome compile sample-levoit-400s-configuration.yaml
   esptool --port <PORT> write_flash 0x0 .esphome/build/levoit-core400s/build/firmware.factory.bin
   ```
4. Power-cycle without `IO0` grounded, confirm Wi-Fi comes up, reassemble, and use OTA from there on.
5. Pictures and relevant information: https://community.openhab.org/t/levoit-air-purifiers-killing-the-vesync-app-and-going-local

---

## Credits & License

- **Core 400S driver rewrite & docs:** **Antigravity** with [@SeveranExp](https://github.com/SeveranExp).
- **Original project:** [@acvigue](https://github.com/acvigue/esphome-levoit-air-purifier) & contributors. Protocol research hat-tip to [@mulcmu](https://github.com/mulcmu/esphome-levoit-core400s) and [@tuct](https://github.com/tuct/levoit).
- **License:** Dual MIT (Python) / GPLv3 (C++), matching ESPHome — see [LICENSE](LICENSE).
