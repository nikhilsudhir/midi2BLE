# Changelog

All notable changes to this project are documented here.

---

## [Unreleased]

### Fixed

#### Firmware (2.9.0)
- Missing and stuck notes when several keys were played together over Bluetooth. Eight USB reads are now kept waiting, USB runs on its own core, notes are queued and retried, and each Note Off is sent twice
- Battery percentage no longer flickers: readings are averaged, and it only falls on battery and rises on USB power

### Added

#### Firmware (2.2.0)
- Firmware updates over Wi-Fi: flip the mode switch 6 times quickly to open the `MIDI2BLE-UPDATE` network, with a password shown on the OLED (random, made once per board) and an upload page at `http://192.168.4.1`
- Automatic rollback if new firmware fails to start, and update mode opens after three crashes in a row

### Changed

#### Firmware
- New status screen, rotated 180°: battery icon and percentage, time left on battery, and charging state with time to full on USB power. Times are estimates, not yet measured
- Moving the mode switch now restarts into the new mode by itself (it was only read at startup)
- Flash layout now has two firmware slots (`partitions.csv`). Boards on the old layout need one wired flash

---

## [2.1.0] — 12/2026 (prototype 1 order)

Built from the original v1 layout, so the enclosure-facing parts are unchanged: board outline (75 × 40 mm), mounting holes, J1, J2, J4, J6, SW1–SW3 and U4 are in the same positions, and the existing MCAD fits. This revision replaces the unbuilt 2.0.0 redesign, which is archived in `hardware/ecad/v2.0/`. Fabrication files are in `hardware/ecad/fab/`.

### Fixed

#### ECAD (prototype 1 revision)
- Charger part set to BQ24074RGTT throughout (safety timer disabled via TMR to GND)
- TPS62162 FB tied to GND (per datasheet, for the fixed 3.3 V version)
- Buck and boost EN/VIN now on the charger output (VSYS) rather than an isolated net
- TLV61047 boost topology corrected: inductor L2 VSYS→SW, B5819W Schottky D3 SW→BOOST_5V, FB divider R15 309k / R16 100k (about 5.05 V)
- Boost EN driven by MODE_SEL, so it runs only in wireless mode
- TPS2116 MODE tied to 3V3 (manual mode), PR1 driven by MODE_SEL; R13/R14 removed
- TS3USB30E: OE grounded (always enabled), S driven by MODE_SEL; D1/D2 swapped so wireless mode routes the keyboard to the ESP32
- Battery sense divider R11 220k → 100k (2:1, matches firmware)
- VSYS bulk capacitor C6 100nF → 10uF (BQ24074 OUT needs 4.7–47 µF)
- BQ24074 ITERM (pin 15) now floating: default 10 % termination (it was tied to GND, which gave 0 A termination, so charging never ended)
- ILIM R4 1k → 1.1k (1k was below the 1.1k datasheet minimum); input limit about 1.46 A
- ISET R3 590 → 887 Ω 1 %: 1.0 A charge (0.25C for 4000 mAh), which reduces charger heating
- Boost output C4 10uF → 22uF (TI requires 10 µF effective); C5 → 1uF across the diode/GND loop
- ESP32 EN RC C11 100nF → 1uF (Espressif recommended reset delay)

### Added

#### ECAD
- USB-power sensing: BQ24074 PGOOD → ESP32 IO5 (net VBUS_PGOOD) with 10k pull-up R17; it no longer goes to the unused TPS62162 PG pin

#### Firmware
- Wired mode: if the USB-C port is unpowered for 5 s, show "NO USB POWER / SLEEPING", turn the OLED off and deep-sleep. Plugging in USB power or switching to wireless wakes it
- Mode switch input no longer uses the internal pull-up (the board has a 10k pull-down)
- PCB rerouted for all of the above; enclosure-facing parts (outline, holes, J1, J2, J4, J6, SW1–SW3, U4) unchanged

---

## [2.0.0] — 05/2026 (superseded, not fabricated; archived in `hardware/ecad/v2.0/`)

Review notes recorded during the 2.1.0 work, kept for history:
- MT3608 FB divider top resistor (R7) connects to the switch node rather than BOOST_5V; 180k/51k with VREF 0.6 V would give about 2.7 V
- MT3608 EN is tied to U1_OUT (always on), not MODE_SEL
- TS3USB30E S polarity is inverted relative to the firmware (MODE_SEL HIGH = wireless routes the keyboard to the host port)
- ILIM 1k is below the 1.1k datasheet minimum; battery divider 220k/100k doesn't match the firmware's 2:1 ratio
- The 80 × 50 mm layout moves every enclosure-facing part and has no mounting holes


### Changed — Power Section

#### U1 — Battery Charger
- Replaced BQ24079RGTT with BQ24075RGT
- Fixes SYSOFF floating issue — BQ24075 does not have a SYSOFF pin

#### U3 — 5V Boost Converter
- Replaced TLV61047DDC with MT3608 (SOT-23-6) + external SS14 Schottky diode
- FB divider: R_upper = 68kΩ, R_lower = 8.2kΩ → 5.0V output
- EN pin driven by MODE_SEL GPIO — boost disabled in passthrough mode

#### U2 — 3.3V Buck Regulator (TPS62162DSG, unchanged IC)
- EN fix: previously tied to U3 VIN causing circular startup dependency; now connected directly to U1_OUT
- FB fix: previously connected to SYS_3V3 (wrong); now tied to GND

#### Miscellaneous Power
- R5 removed — 10kΩ VBUS_IN to GND bleed resistor served no purpose

### Changed — USB Switching (U6 TS3USB30E, unchanged IC)
- OE pin: previously driven by MODE_SEL (disconnected switch in one mode); now tied directly to GND (switch always enabled)

### Changed — ESP32 GPIO Assignments
- OLED SPI reassigned from GPIO11/12 → GPIO35/36 (GPIO11/12 conflict with octal flash on N8R2 variant)
- MODE_SEL reassigned from GPIO0 → GPIO2 (GPIO0 is boot strapping pin)

---

## [1.0.0] — 04/2026

### Known Issues (reason for v2 redesign)
- SYSOFF pin on BQ24079 left floating — internally pulled HIGH through 5MΩ to VBAT, disabling battery output and charging entirely; board appeared completely dead
- U2 EN tied to U3 VIN causing circular startup dependency
- U2 FB incorrectly connected to SYS_3V3 instead of GND
- U6 OE driven by MODE_SEL instead of tied to GND, disconnecting USB switch in one mode
- OLED SPI on GPIO11/12 conflicting with octal flash on ESP32-S3-WROOM-1-N8R2
- MODE_SEL on GPIO0 (boot strapping pin) causing boot issues

### Added

#### ECAD
- 7-sheet KiCad schematic — ERC clean
- Full 4-layer PCB routing complete — DRC clean
- Board: 100×40mm, JLCPCB JLC04161H-7628 stackup
- Surface finish: HASL, black soldermask
- Mounting holes: M2.5

#### MCAD
- Enclosure body v1 designed in Fusion 360 — USB-C cutout for keyboard port, fitment verified against reference keyboard model
- Rudimentary reference keyboard model created to assist with clearance and alignment

---

## [0.4.1] — 04/2026

### Added
- Full USB device name on screen — reads both manufacturer and product strings from USB descriptor, word-wraps to second line if longer than 21 characters
- Battery monitor code complete — ADC oneshot on GPIO4 with curve/line fitting calibration, battery bar and percentage on display; pending physical wiring (100kΩ resistors)

### Fixed
- Display driver rewritten for SH1106 compatibility — switched from horizontal addressing mode (SSD1306 only) to page-by-page writes which work on both SH1106 and SSD1306
- Charge pump command corrected for SH1106 (0xAD, 0x8B)
- Mode switch moved from GPIO0 to GPIO2 to avoid conflict with ESP32-S3 boot pin
- Build errors resolved — wrong USB host function name (`usb_host_device_info`), unused static function ordering

### Changed
- Display rotated 180° via segment remap and COM scan direction commands
- All screen text centred

---

## [0.4.0] — 04/2026

### Added
- GPIO mode switch — HIGH = WIRELESS (BLE), LOW = PASSTHROUGH (wired); reads at boot with internal pull-up
- Mode change detection via NVS — shows restart screen and reboots cleanly when switch position changes
- SH1106 SPI OLED display driver (128×64) with built-in 5×7 bitmap font
- Status screens for both modes — BLE connection state, USB device name, MIDI activity indicator
- USB product and manufacturer strings read from device descriptor and shown on screen
- 1 Hz OLED update task
- `mode_manager`, `oled_display`, and `battery` modules added as separate files

### Changed
- NVS initialisation moved to `app_main` so all modules share one init
- `app_main` branches on mode — PASSTHROUGH skips BLE and USB host entirely

---

## [0.3.0] — 04/2026

### Added
- MIDI panic on USB disconnect — sends Note Off for all active notes, plus CC 123 (All Notes Off) and CC 120 (All Sound Off) on all 16 channels
- Active note tracking per channel to avoid duplicate Note Off messages
- BLE advertising restarts automatically on every disconnect

### Changed
- Cleaned up repository structure — removed devcontainer, tidied .gitignore, added LICENSE and README

---

## [0.2.0] — 04/2026

### Added
- Full BLE MIDI peripheral implementation (Apple BLE MIDI spec)
- NimBLE GATT service with correct service and characteristic UUIDs
- MIDI forwarding from USB to BLE with proper timestamp framing
- Akai MPK Mini III confirmed working end-to-end

---

## [0.1.0] — 03/2026

### Added
- ESP32-S3 running as USB MIDI host
- USB MIDI device enumeration and MIDI Streaming interface detection
- Raw MIDI data passthrough to serial monitor for verification
