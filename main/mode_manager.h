#pragma once

#include <stdbool.h>
#include "driver/gpio.h"

// Physical pin connected to the mode-select switch.
// HIGH = WIRELESS (BLE), LOW = PASSTHROUGH (wired).
#define MODE_GPIO  GPIO_NUM_2

// Charger (BQ24074) PGOOD, open drain with a 10k pull-up (R17) to 3V3.
// LOW = valid USB-C input power present, HIGH = running from battery.
#define VBUS_SENSE_GPIO  GPIO_NUM_5

typedef enum {
    MODE_WIRELESS    = 0,
    MODE_PASSTHROUGH = 1,
} device_mode_t;

/**
 * Read the mode GPIO at boot and detect mode changes via NVS.
 * If the mode changed since the last boot, shows a restart screen on the OLED
 * and calls esp_restart() — this function does not return in that case.
 * NVS must be initialised before calling this.
 */
void mode_manager_init(void);

/**
 * Return the mode determined at boot. Valid after mode_manager_init().
 */
device_mode_t mode_manager_get(void);

/** Set up the mode switch and USB power inputs. mode_manager_init() calls this. */
void mode_manager_gpio_init(void);

/** Raw switch position: true = WIRELESS end. */
bool mode_manager_switch_level(void);

/** Save the current switch position, so the next boot doesn't see it as a change. */
void mode_manager_save_switch(void);

/**
 * True once the mode switch no longer matches the mode chosen at boot.
 */
bool mode_manager_switch_moved(void);

/**
 * Save the new switch position, show the restart screen and restart into the
 * new mode. Does not return.
 */
void mode_manager_restart(void);

/**
 * True when the USB-C port is supplying power (charger PGOOD low).
 * Valid after mode_manager_init().
 */
bool mode_manager_usb_power_present(void);

/**
 * Enter deep sleep. Wakes (full reboot) when USB-C power is connected
 * or the mode switch is moved to WIRELESS. Does not return.
 */
void mode_manager_deep_sleep(void);
