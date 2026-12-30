#include "mode_manager.h"
#include "oled_display.h"
#include "ota_update.h"

#include "driver/gpio.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_sleep.h"
#include "driver/rtc_io.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define TAG          "MODE"
#define NVS_NS       "mode_mgr"
#define NVS_KEY      "mode"
#define RESTART_DELAY_MS  2000

static device_mode_t s_mode = MODE_WIRELESS;

static device_mode_t read_switch(void)
{
    return gpio_get_level(MODE_GPIO) ? MODE_WIRELESS : MODE_PASSTHROUGH;
}

void mode_manager_gpio_init(void)
{
    // Coming back from deep sleep: release the RTC hold on the wake pins
    rtc_gpio_deinit(MODE_GPIO);
    rtc_gpio_deinit(VBUS_SENSE_GPIO);

    // Mode switch: external pull-down R9 (WIRED) / 100R to 3V3 via SW3 (WIRELESS).
    // VBUS sense: external pull-up R17. No internal pulls needed on either.
    gpio_config_t io_cfg = {
        .pin_bit_mask      = (1ULL << MODE_GPIO) | (1ULL << VBUS_SENSE_GPIO),
        .mode              = GPIO_MODE_INPUT,
        .pull_up_en        = GPIO_PULLUP_DISABLE,
        .pull_down_en      = GPIO_PULLDOWN_DISABLE,
        .intr_type         = GPIO_INTR_DISABLE,
    };
    gpio_config(&io_cfg);
}

bool mode_manager_switch_level(void)
{
    return gpio_get_level(MODE_GPIO) != 0;
}

void mode_manager_save_switch(void)
{
    nvs_handle_t nvs;
    if (nvs_open(NVS_NS, NVS_READWRITE, &nvs) == ESP_OK) {
        nvs_set_u8(nvs, NVS_KEY, (uint8_t)read_switch());
        nvs_commit(nvs);
        nvs_close(nvs);
    }
}

void mode_manager_init(void)
{
    mode_manager_gpio_init();

    // HIGH = WIRELESS, LOW = PASSTHROUGH
    s_mode = read_switch();
    ESP_LOGI(TAG, "Mode: %s",
             s_mode == MODE_WIRELESS ? "WIRELESS" : "PASSTHROUGH");

    // Detect mode change via NVS — restart once to reinitialise cleanly
    nvs_handle_t nvs;
    if (nvs_open(NVS_NS, NVS_READWRITE, &nvs) == ESP_OK) {
        uint8_t stored = 0xFF;
        nvs_get_u8(nvs, NVS_KEY, &stored);

        // A deep-sleep wake is already a full reboot, so no extra restart is needed
        bool changed = (stored != 0xFF) && (stored != (uint8_t)s_mode)
                       && (esp_reset_reason() != ESP_RST_DEEPSLEEP);

        // Always persist the current mode
        nvs_set_u8(nvs, NVS_KEY, (uint8_t)s_mode);
        nvs_commit(nvs);
        nvs_close(nvs);

        if (changed) {
            ESP_LOGW(TAG, "Mode changed (was %d, now %d) — restarting",
                     stored, (uint8_t)s_mode);
            oled_show_mode_change();          // blocks for RESTART_DELAY_MS
            ota_confirm_firmware();
            esp_restart();
        }
    }
}

device_mode_t mode_manager_get(void)
{
    return s_mode;
}

bool mode_manager_switch_moved(void)
{
    return read_switch() != s_mode;
}

void mode_manager_restart(void)
{
    ESP_LOGW(TAG, "Mode switch moved, restarting");
    // Save the new mode now so the next boot doesn't restart a second time
    mode_manager_save_switch();
    // Blocks ~2 s, which also lets the USB disconnect release any held notes
    oled_show_mode_change();
    ota_confirm_firmware();
    esp_restart();
}

bool mode_manager_usb_power_present(void)
{
    return gpio_get_level(VBUS_SENSE_GPIO) == 0;
}

void mode_manager_deep_sleep(void)
{
    ota_confirm_firmware();   // waking counts as a restart
    ESP_LOGI(TAG, "Entering deep sleep (wake on USB power or WIRELESS)");

    // Wake when the mode switch goes HIGH (WIRELESS) ...
    rtc_gpio_init(MODE_GPIO);
    rtc_gpio_set_direction(MODE_GPIO, RTC_GPIO_MODE_INPUT_ONLY);
    rtc_gpio_pullup_dis(MODE_GPIO);
    rtc_gpio_pulldown_dis(MODE_GPIO);
    ESP_ERROR_CHECK(esp_sleep_enable_ext0_wakeup(MODE_GPIO, 1));

    // ... or when USB-C power appears (PGOOD pulls LOW)
    rtc_gpio_init(VBUS_SENSE_GPIO);
    rtc_gpio_set_direction(VBUS_SENSE_GPIO, RTC_GPIO_MODE_INPUT_ONLY);
    rtc_gpio_pullup_dis(VBUS_SENSE_GPIO);
    rtc_gpio_pulldown_dis(VBUS_SENSE_GPIO);
    ESP_ERROR_CHECK(esp_sleep_enable_ext1_wakeup_io(1ULL << VBUS_SENSE_GPIO,
                                                    ESP_EXT1_WAKEUP_ANY_LOW));

    esp_deep_sleep_start();
}
