# midi2BLE: prototype 1 fabrication package

Generated from `../midi2BLE.kicad_pcb` / `../midi2BLE.kicad_sch` (KiCad 10).
DRC: 0 violations, 0 unconnected. ERC: only known benign items (bidirectional pin vs PWR_FLAG, local BQ24074 symbol library).

## Files

| File | Use |
|---|---|
| `midi2BLE-gerbers.zip` | **Upload this for the PCB.** 4 copper layers, paste, mask, silk, edge cuts, Excellon drills (PTH + NPTH), Gerber job file |
| `midi2BLE-BOM-JLCPCB.csv` | BOM in JLCPCB assembly format (Comment / Designator / Footprint / LCSC Part #) |
| `midi2BLE-CPL-JLCPCB.csv` | Pick-and-place in JLCPCB format (Designator / Mid X / Mid Y / Layer / Rotation) |
| `midi2BLE-bom.csv`, `midi2BLE-pos.csv` | Same data in KiCad's native export format |
| `gerbers/` | Unzipped Gerbers and drill files |

## PCB order settings

| Setting | Value |
|---|---|
| Layers | 4 |
| Dimensions | 75.05 × 40.05 mm |
| Thickness | 1.6 mm |
| Stackup | JLC04161H-7628 |
| Min track / spacing | 0.15 mm / 0.1 mm (USB pairs 0.2 mm) |
| Min via | 0.45 mm pad / 0.2 mm drill |
| Surface finish | HASL (lead-free HASL or ENIG also fine) |
| Solder mask | Black |
| Via covering | Tented |

## Assembly notes

- **U4 must be ESP32-S3-WROOM-1-N8** (no PSRAM). The R8/R2 PSRAM variants use GPIO35/36 internally, and the OLED is wired to those pins.
- **L1/L2:** 2.2 µH, 1008 (2520), saturation current at least 1.5 A.
- **R3 (887 Ω)** must be 1%. It sets the 1.0 A charge current.
- **LCSC part numbers** are left blank: pick them in JLCPCB's BOM matcher, matching the Comment column.
- **Check rotations in JLCPCB's placement preview**, especially U1, U2, U3, U5, U6, D1–D3. KiCad and JLCPCB sometimes use different zero-rotation conventions for some packages.
- Test points (TP1–TP6) are bare pads and are excluded from the BOM/CPL.
- Through-hole parts (J4, SW3, J1 shell pins) can be hand-soldered if your assembly service doesn't do THT.

## Bring-up order

1. With nothing connected, check VBUS_IN, VSYS, SYS_3V3, BOOST_5V and BAT for shorts to GND.
2. Power from USB-C only, no battery (current-limited 5 V / 300 mA if possible). Expect SYS_3V3 ≈ 3.3 V and VSYS ≈ 4.4 V.
3. Flash the firmware over TX0/RX0/GND/3V3 test points (hold BOOT, tap RST). The ESP32's native USB is not routed to the USB-C port.
4. **Check the battery lead polarity before plugging it in: J2 pin 1 = GND.** There is no reverse-polarity protection.
5. Switch to WIRELESS with no keyboard attached and check BOOST_5V ≈ 5.05 V, then attach the keyboard.
