#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "usb/usb_host.h"

#include "mode_manager.h"
#include "oled_display.h"
#include "battery.h"
#include "ble_midi.h"
#include "ota_update.h"

// USB runs on core 1, away from Bluetooth on core 0
#define USB_CORE                1
#define HOST_LIB_TASK_PRIORITY  10
#define CLASS_TASK_PRIORITY     11
#define OLED_TASK_PRIORITY      1

extern void class_driver_task(void *arg);
extern void class_driver_client_deregister(void);

static const char *TAG = "MAIN";

// ---- USB host task (WIRELESS mode only) ------------------------------------

static void usb_host_lib_task(void *arg)
{
    ESP_LOGI(TAG, "Installing USB Host Library");
    usb_host_config_t host_config = {
        .skip_phy_setup = false,
        .intr_flags     = ESP_INTR_FLAG_LOWMED,
        .peripheral_map = BIT0,
    };
    ESP_ERROR_CHECK(usb_host_install(&host_config));

    xTaskNotifyGive(arg);  // signal app_main that USB host is ready

    bool has_clients = true;
    bool has_devices = false;
    while (has_clients) {
        uint32_t event_flags;
        ESP_ERROR_CHECK(usb_host_lib_handle_events(portMAX_DELAY, &event_flags));
        if (event_flags & USB_HOST_LIB_EVENT_FLAGS_NO_CLIENTS) {
            if (usb_host_device_free_all() == ESP_OK) {
                has_clients = false;
            } else {
                has_devices = true;
            }
        }
        if (has_devices && (event_flags & USB_HOST_LIB_EVENT_FLAGS_ALL_FREE)) {
            has_clients = false;
        }
    }
    ESP_ERROR_CHECK(usb_host_uninstall());
    vTaskSuspend(NULL);
}

// ---- OLED update task (always running) -------------------------------------

static void oled_update_task(void *arg)
{
    while (1) {
        oled_set_battery(battery_get_percent());
        oled_update();
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

// ---- Wired-mode power monitor (PASSTHROUGH only) ---------------------------
// In wired mode the ESP32 is out of the data path. When the USB-C port is not
// supplying power the board would otherwise run the ESP32 + OLED from the
// battery for nothing, so after a short grace period it deep-sleeps until USB
// power returns or the switch is moved to WIRELESS.

#define WIRED_NO_POWER_GRACE_S  5

static void wired_power_task(void *arg)
{
    int no_power_s = 0;
    while (1) {
        bool usb = mode_manager_usb_power_present();
        oled_set_usb_connected(usb, "");
        no_power_s = usb ? 0 : no_power_s + 1;
        if (no_power_s >= WIRED_NO_POWER_GRACE_S) {
            oled_show_sleep_and_off();
            mode_manager_deep_sleep();   // does not return
        }
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

// ---- Mode switch monitor (always running) ----------------------------------
// Moving the switch restarts into the other mode. Flipping it quickly
// UPDATE_FLIPS times restarts into firmware update mode instead.

#define SWITCH_POLL_MS    20
#define SWITCH_SETTLE_MS  700   // no flips for this long ends a series
#define UPDATE_FLIPS      6

static void switch_task(void *arg)
{
    bool last = mode_manager_switch_level();
    int flips = 0;
    int still_ms = 0;
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(SWITCH_POLL_MS));
        bool now = mode_manager_switch_level();
        if (now != last) {
            last = now;
            // Changes on back-to-back polls are contact bounce
            if (still_ms >= 2 * SWITCH_POLL_MS) flips++;
            still_ms = 0;
            if (flips >= UPDATE_FLIPS) ota_request_restart();
            continue;
        }
        still_ms += SWITCH_POLL_MS;
        if (still_ms >= SWITCH_SETTLE_MS) {
            if (mode_manager_switch_moved()) mode_manager_restart();
            flips = 0;
        }
    }
}

// ---- Entry point -----------------------------------------------------------

void app_main(void)
{
    // NVS must be first — BLE, mode_manager, and battery all depend on it
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // OLED before mode_manager so the "MODE CHANGED" screen can be shown
    oled_init();

    // Update mode replaces the normal firmware until the next restart
    if (ota_boot_requested()) {
        mode_manager_gpio_init();
        ota_run();
    }

    // Read mode GPIO and check for mode change (may restart here)
    mode_manager_init();
    device_mode_t mode = mode_manager_get();
    oled_set_mode(mode);

    battery_init();
    ota_start_health_timer();

    xTaskCreate(switch_task, "switch", 4096, NULL, OLED_TASK_PRIORITY + 1, NULL);

    // Start the 1 Hz OLED update task
    xTaskCreate(oled_update_task, "oled", 3072, NULL, OLED_TASK_PRIORITY, NULL);

    if (mode == MODE_WIRELESS) {
        ESP_LOGI(TAG, "Starting in WIRELESS mode");

        // BLE MIDI peripheral (NVS already initialised above)
        ble_midi_init();

        // USB host library task
        BaseType_t ok;
        ok = xTaskCreatePinnedToCore(usb_host_lib_task,
                                     "usb_host",
                                     4096,
                                     xTaskGetCurrentTaskHandle(),
                                     HOST_LIB_TASK_PRIORITY,
                                     NULL, USB_CORE);
        assert(ok == pdTRUE);

        // Wait for USB host to be installed before spawning the class driver
        ulTaskNotifyTake(false, pdMS_TO_TICKS(1000));

        // Class driver task
        ok = xTaskCreatePinnedToCore(class_driver_task,
                                     "class",
                                     10 * 1024,
                                     NULL,
                                     CLASS_TASK_PRIORITY,
                                     NULL, USB_CORE);
        assert(ok == pdTRUE);

    } else {
        // PASSTHROUGH — neither BLE nor USB host is started.
        // The hardware routes the MIDI signal directly; the ESP32-S3 only
        // manages the display and battery monitor, and deep-sleeps when the
        // USB-C port is not powered (see wired_power_task).
        ESP_LOGI(TAG, "Starting in PASSTHROUGH (wired) mode");
        xTaskCreate(wired_power_task, "wired_pwr", 3072, NULL, OLED_TASK_PRIORITY, NULL);
    }
}
