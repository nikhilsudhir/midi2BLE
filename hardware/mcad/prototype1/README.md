# Prototype 1 enclosure

Slides onto the back of an Akai MPK Mini mk3. The USB-B position comes from the
keyboard model in `../midi2BLE.f3d`; connector and hole positions come from
`hardware/ecad/midi2BLE.kicad_pcb`. The first test piece confirmed the USB
position; its clip was loose, so the clips now sit against the keyboard ridge, measured 14 mm from the back.
The full enclosure has not been printed yet.

## Print (PETG, 0.2 mm layers, no supports)

| File | Bed side | Walls / infill |
|---|---|---|
| `print_first_fit_gauge.stl` | as supplied | 3 / 20% |
| `print_first_screen_gauge.stl` | as supplied | 3 / 20% |
| `top_shell.stl` | roof down (as supplied) | 3 / 20% |
| `base.stl` | flat (as supplied) | 4 / 30% |
| `plug_holder.stl` | ears down (as supplied) | 4 / 40% |
| `screen_clamp.stl` | flat (as supplied) | 3 / 30% |
| `battery_cover.stl` | flat (as supplied) | 3 / 100% |
| `switch_cap.stl` | wide plate down (as supplied) | 3 / 100% |

`midi2BLE_enclosure_all_parts.3mf` holds the six real parts. The STEP file also has
stand-ins for the board, battery, screen, plug and keyboard. It still shows the older plug holder, which was open at
the front.

The MIDI2BLE logo is engraved 0.6 mm deep in the roof, from the board silkscreen (`midi2ble_logo.svg`).
Switch symbols are on the back: USB at the end nearest the USB-C port, Bluetooth at the far end.

PLA also works for a prototype. Bend the clips gently, drive the screws slowly, and keep it out of hot cars and
direct sun, where PLA softens.

## Measure before printing the real parts

| Item | Assumed | Limit |
|---|---|---|
| Battery | 93 x 61 x 6.5 mm | 95 x 62 x 7 mm |
| OLED module | Keyestudio KS0056 V2.0, 36 x 33 mm (measured) | 36.4 x 34 mm |
| USB-B plug body | 11 x 10 x 25 mm (measured) | must match closely; try it in the holder first |
| USB-B metal end | 8 x 7.3 mm (USB standard, not measured) | 8.4 mm wide; the holder's front slot is 8.6 mm |
| USB-B metal showing when fully plugged in | 4 mm (measured) | sets how deep the plug sits |

## Screws

Self-tapping for plastic: 6 x M2.5x10 (base, plug holder), 7 x M2.5x5 (board, screen clamp).
Do not use longer screws for the board: they could push through the roof.

## Assembly

1. Shell roof down. Peel the film off the screen. Put it in its frame, glass to the window and pins to the back wall, then screw on the clamp. Keep the clamp off the screen's ribbon.
2. Lay the USB-B plug in the holder, with its metal through the front slot and its cable through the back slot. The
   plastic body sits between the two walls, so it can't slide out either way. Slide both forward so the metal goes
   through the front opening. Tighten the two holder screws until just snug; a small gap above the holder's ears is normal.
3. Push the switch cap onto the switch lever, wide plate towards the board. Tilt the board in, parts facing you, so the
   USB-C port and the cap go into the back wall first, then lower the front edge. Four M2.5x5.
4. Stick the battery to the base with 1 mm foam tape. Keep the tape off the two clip strips between the slots,
   so they can bend freely. Nothing may press on the battery. Lay the battery cover
   on top of it with thin double-sided tape, under J4.
5. Check the battery polarity (J2 pin 1 is GND), connect the cables, close the base.
   Jumper plugs on J4 must be pushed fully down, with their wires bent flat and sideways. J2 and J6 need JST PH cables.
6. Hold the keyboard off the table and slide the enclosure on until the clips click.
