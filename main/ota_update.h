#pragma once

#include <stdbool.h>

/**
 * True if this boot should run the updater instead of the normal firmware:
 * either ota_request_restart() asked for it, or the firmware has crashed
 * several times in a row. Call once, early in app_main.
 */
bool ota_boot_requested(void);

/** Restart into update mode. Does not return. */
void ota_request_restart(void);

/**
 * Run update mode: opens a password-protected Wi-Fi network, shows its details
 * on the OLED and serves an upload page. NVS and the OLED must be initialised.
 * Does not return; ends in a restart.
 */
void ota_run(void);

/**
 * Keep the running firmware. Until this is called, a restart of freshly
 * installed firmware goes back to the previous version, so call it before
 * every deliberate restart or deep sleep. Harmless to call again.
 */
void ota_confirm_firmware(void);

/** Confirm the firmware and clear the crash count after a stable period. */
void ota_start_health_timer(void);
