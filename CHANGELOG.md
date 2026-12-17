# Changelog

All notable changes to this project are documented here.

---

## [Unreleased]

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

## [1.0.0] — 04/2026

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
