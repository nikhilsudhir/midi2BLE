#pragma once
#include <stdint.h>

/**
 * Initialize the BLE MIDI peripheral and start advertising.
 * Call once from app_main before any tasks that use ble_midi_send().
 */
void ble_midi_init(void);

/**
 * Queue 1–3 raw MIDI bytes to be sent over BLE MIDI, in order.
 * No-ops if no host is connected.
 */
void ble_midi_send(const uint8_t *midi_bytes, int len);
