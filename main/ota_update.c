/*
 * Firmware updates over Wi-Fi.
 *
 * Update mode is a separate boot path: BLE and USB are not started. The ESP32
 * opens its own Wi-Fi network and serves a page where a firmware .bin can be
 * uploaded. The password is random, made once per board, kept in NVS and shown
 * only on the OLED.
 *
 * The new image goes into the unused app slot and is checked before it is
 * selected. If it then fails to start, the bootloader returns to the old one.
 */

#include "ota_update.h"
#include "mode_manager.h"
#include "oled_display.h"

#include <stdio.h>
#include <string.h>
#include "bootloader_random.h"
#include "esp_app_desc.h"
#include "esp_app_format.h"
#include "esp_attr.h"
#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_ota_ops.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"

#define TAG              "OTA"
#define AP_SSID          "MIDI2BLE-UPDATE"
#define PASS_LEN         8
#define IDLE_TIMEOUT_S   600
#define HEALTHY_AFTER_S  20
#define MAX_CRASHES      3
#define CHUNK            4096
#define REQUEST_MAGIC    0x4F544131u  // "OTA1"
#define COUNT_MAGIC      0x43524153u  // "CRAS"

// Kept through a restart, lost at power-off
static RTC_NOINIT_ATTR uint32_t s_request;
static RTC_NOINIT_ATTR uint32_t s_crash_magic;
static RTC_NOINIT_ATTR uint32_t s_crashes;

static char          s_pass[PASS_LEN + 1];
static volatile bool s_busy = false;   // an upload is running
static volatile bool s_done = false;   // new firmware is installed

// ---------------------------------------------------------------------------
// Boot decisions
// ---------------------------------------------------------------------------

bool ota_boot_requested(void)
{
    esp_reset_reason_t why = esp_reset_reason();
    if (s_crash_magic != COUNT_MAGIC || why == ESP_RST_POWERON) {
        s_crash_magic = COUNT_MAGIC;
        s_crashes = 0;
    }
    if (why == ESP_RST_PANIC || why == ESP_RST_INT_WDT ||
        why == ESP_RST_TASK_WDT || why == ESP_RST_WDT) {
        s_crashes++;
    }

    bool requested = (why == ESP_RST_SW) && (s_request == REQUEST_MAGIC);
    s_request = 0;
    if (s_crashes >= MAX_CRASHES) {
        ESP_LOGE(TAG, "%u crashes in a row, opening update mode", (unsigned)s_crashes);
        s_crashes = 0;
        requested = true;
    }
    return requested;
}

void ota_request_restart(void)
{
    ota_confirm_firmware();
    s_request = REQUEST_MAGIC;
    esp_restart();
}

void ota_confirm_firmware(void)
{
    esp_ota_img_states_t state;
    if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK
        && state == ESP_OTA_IMG_PENDING_VERIFY) {
        ESP_LOGI(TAG, "New firmware confirmed");
        esp_ota_mark_app_valid_cancel_rollback();
    }
}

static void health_task(void *arg)
{
    vTaskDelay(pdMS_TO_TICKS(HEALTHY_AFTER_S * 1000));
    ota_confirm_firmware();
    s_crashes = 0;
    vTaskDelete(NULL);
}

void ota_start_health_timer(void)
{
    xTaskCreate(health_task, "health", 3072, NULL, 1, NULL);
}

// ---------------------------------------------------------------------------
// Web page
// ---------------------------------------------------------------------------

static const char PAGE[] =
"<!doctype html><html lang=en><meta charset=utf-8>"
"<meta name=viewport content='width=device-width,initial-scale=1'>"
"<title>midi2BLE update</title><style>"
"body{font:16px system-ui,sans-serif;max-width:26rem;margin:3rem auto;padding:0 1rem;color:#222}"
"button{font:inherit;padding:.6rem 1.2rem;margin-top:1rem}progress{width:100%%;margin-top:1rem}"
"</style><h1>midi2BLE update</h1><p>Installed version: <b>%s</b></p>"
"<p>Choose <code>midi2BLE.bin</code>.</p><input type=file id=f accept=.bin><br>"
"<button id=b>Install</button><progress id=p max=100 value=0 hidden></progress>"
"<p id=m role=status></p><script>"
"const $=i=>document.getElementById(i);$('b').onclick=()=>{const f=$('f').files[0];"
"if(!f){$('m').textContent='Choose a file first.';return}"
"$('b').disabled=true;$('p').hidden=false;$('m').textContent='Installing. Keep the power on.';"
"const x=new XMLHttpRequest();x.open('POST','/update');x.setRequestHeader('X-Midi2ble','1');"
"x.upload.onprogress=e=>{$('p').value=100*e.loaded/e.total};"
"x.onload=()=>{$('m').textContent=x.responseText;$('b').disabled=x.status==200};"
"x.onerror=()=>{$('m').textContent='Connection lost. Check the screen on the box.';$('b').disabled=false};"
"x.send(f)}</script></html>";

static esp_err_t page_get(httpd_req_t *req)
{
    static char html[sizeof(PAGE) + 40];
    snprintf(html, sizeof(html), PAGE, esp_app_get_description()->version);
    httpd_resp_set_type(req, "text/html");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_sendstr(req, html);
}

// ---------------------------------------------------------------------------
// Upload
// ---------------------------------------------------------------------------

static void show_network(void)
{
    char pass[22], ver[22];
    snprintf(pass, sizeof(pass), "PASS: %s", s_pass);
    snprintf(ver, sizeof(ver), "VERSION: %.12s", esp_app_get_description()->version);
    const char *lines[] = {
        "UPDATE MODE", "WIFI: " AP_SSID, pass, "",
        "OPEN 192.168.4.1", ver, "", "FLIP SWITCH TO EXIT",
    };
    oled_show_lines(lines, 8);
}

static void show_progress(int pct)
{
    char line[22];
    snprintf(line, sizeof(line), "%d%%", pct);
    const char *lines[] = { "", "INSTALLING UPDATE", "", line, "", "KEEP POWER ON" };
    oled_show_lines(lines, 6);
}

/** Read exactly len bytes, riding out short network stalls. */
static bool recv_all(httpd_req_t *req, char *buf, size_t len)
{
    int stalls = 0;
    while (len > 0) {
        int n = httpd_req_recv(req, buf, len);
        if (n == HTTPD_SOCK_ERR_TIMEOUT && ++stalls < 6) continue;
        if (n <= 0) return false;
        stalls = 0;
        buf += n;
        len -= n;
    }
    return true;
}

/** Reject anything that is not midi2BLE firmware for this chip. */
static const char *check_image(const char *buf, size_t len)
{
    const size_t desc_at = sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t);
    esp_image_header_t head;
    esp_app_desc_t desc;
    if (len < desc_at + sizeof(desc)) return "That file is too small.";
    memcpy(&head, buf, sizeof(head));
    memcpy(&desc, buf + desc_at, sizeof(desc));
    if (head.magic != ESP_IMAGE_HEADER_MAGIC || desc.magic_word != ESP_APP_DESC_MAGIC_WORD) {
        return "That is not a firmware file. Choose midi2BLE.bin.";
    }
    if (head.chip_id != CONFIG_IDF_FIRMWARE_CHIP_ID) return "That firmware is for a different chip.";
    if (strncmp(desc.project_name, esp_app_get_description()->project_name,
                sizeof(desc.project_name)) != 0) {
        return "That firmware is not for midi2BLE.";
    }
    return NULL;
}

/** Write the request body to the spare slot. Returns NULL or an error text. */
static const char *install(httpd_req_t *req, char *buf)
{
    const esp_partition_t *slot = esp_ota_get_next_update_partition(NULL);
    size_t total = req->content_len;
    if (!slot) return "No free update slot.";
    if (total > slot->size) return "That file is too big.";

    size_t n = total < CHUNK ? total : CHUNK;
    if (!recv_all(req, buf, n)) return "The upload was interrupted.";
    const char *problem = check_image(buf, n);
    if (problem) return problem;

    esp_ota_handle_t ota;
    if (esp_ota_begin(slot, OTA_WITH_SEQUENTIAL_WRITES, &ota) != ESP_OK) {
        return "Could not start the update.";
    }
    size_t done = 0;
    int shown = -1;
    while (1) {
        if (esp_ota_write(ota, buf, n) != ESP_OK) {
            problem = "Could not write the firmware.";
            break;
        }
        done += n;
        int pct = (int)(done * 100 / total);
        if (pct / 5 != shown) {
            shown = pct / 5;
            show_progress(pct);
        }
        if (done == total) break;
        n = total - done < CHUNK ? total - done : CHUNK;
        if (!recv_all(req, buf, n)) {
            problem = "The upload was interrupted.";
            break;
        }
    }
    if (problem) {
        esp_ota_abort(ota);
        return problem;
    }
    // esp_ota_end checks the image checksum
    if (esp_ota_end(ota) != ESP_OK) return "The file is damaged. Try again.";
    if (esp_ota_set_boot_partition(slot) != ESP_OK) return "Could not select the new firmware.";
    return NULL;
}

static esp_err_t update_post(httpd_req_t *req)
{
    // A custom header stops other web pages from posting here
    char hdr[4];
    if (httpd_req_get_hdr_value_str(req, "X-Midi2ble", hdr, sizeof(hdr)) != ESP_OK) {
        httpd_resp_send_err(req, HTTPD_403_FORBIDDEN, "Use the update page.");
        return ESP_FAIL;
    }
    static char buf[CHUNK];
    s_busy = true;
    const char *problem = install(req, buf);
    if (problem) {
        ESP_LOGE(TAG, "%s", problem);
        // Take in the rest of the file, or the browser reports a lost
        // connection instead of showing the reason
        while (httpd_req_recv(req, buf, CHUNK) > 0) { }
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, problem);
        show_network();
        s_busy = false;
        return ESP_FAIL;    // closes the connection, dropping any unread data
    }
    ESP_LOGI(TAG, "Update installed");
    httpd_resp_sendstr(req, "Installed. The box is restarting.");
    s_done = true;
    return ESP_OK;
}

// ---------------------------------------------------------------------------
// Update mode
// ---------------------------------------------------------------------------

static void make_password(void)
{
    // 32 characters, without the easily confused 0/o and 1/l
    static const char set[] = "abcdefghijkmnpqrstuvwxyz23456789";
    uint8_t r[PASS_LEN];
    bootloader_random_enable();     // true randomness before Wi-Fi is running
    esp_fill_random(r, sizeof(r));
    bootloader_random_disable();
    for (int i = 0; i < PASS_LEN; i++) s_pass[i] = set[r[i] % 32];
    s_pass[PASS_LEN] = '\0';
}

/** Use this board's saved password. The first time, make one and save it. */
static void load_password(void)
{
    nvs_handle_t nvs;
    if (nvs_open("ota", NVS_READWRITE, &nvs) != ESP_OK) {
        make_password();            // still works, but only for this session
        return;
    }
    size_t size = sizeof(s_pass);
    if (nvs_get_str(nvs, "pass", s_pass, &size) != ESP_OK || strlen(s_pass) != PASS_LEN) {
        make_password();
        if (nvs_set_str(nvs, "pass", s_pass) != ESP_OK || nvs_commit(nvs) != ESP_OK) {
            ESP_LOGW(TAG, "Could not save the password");
        }
    }
    nvs_close(nvs);
}

static void start_wifi(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_ap();
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));

    wifi_config_t cfg = { .ap = {
        .ssid           = AP_SSID,
        .ssid_len       = strlen(AP_SSID),
        .channel        = 6,
        .authmode       = WIFI_AUTH_WPA2_PSK,
        .max_connection = 1,
    } };
    strlcpy((char *)cfg.ap.password, s_pass, sizeof(cfg.ap.password));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &cfg));
    ESP_ERROR_CHECK(esp_wifi_start());
}

static void start_server(void)
{
    httpd_handle_t server;
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.stack_size = 8192;
    ESP_ERROR_CHECK(httpd_start(&server, &cfg));
    const httpd_uri_t page = { .uri = "/", .method = HTTP_GET, .handler = page_get };
    const httpd_uri_t post = { .uri = "/update", .method = HTTP_POST, .handler = update_post };
    ESP_ERROR_CHECK(httpd_register_uri_handler(server, &page));
    ESP_ERROR_CHECK(httpd_register_uri_handler(server, &post));
}

void ota_run(void)
{
    ESP_LOGI(TAG, "Update mode");
    load_password();
    start_wifi();
    start_server();
    // Reaching this point means this firmware can be updated again
    ota_confirm_firmware();
    show_network();

    // The switch may still be settling after the flips that led here
    vTaskDelay(pdMS_TO_TICKS(1000));
    bool start_pos = mode_manager_switch_level();
    int moved = 0;
    int64_t idle_since = esp_timer_get_time();
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(100));
        if (s_done) {
            const char *lines[] = { "", "UPDATE INSTALLED", "", "RESTARTING..." };
            oled_show_lines(lines, 4);
            vTaskDelay(pdMS_TO_TICKS(2000));
            break;
        }
        if (s_busy) {
            idle_since = esp_timer_get_time();
            moved = 0;
            continue;
        }
        moved = mode_manager_switch_level() != start_pos ? moved + 1 : 0;
        if (moved >= 3) break;
        if (esp_timer_get_time() - idle_since > IDLE_TIMEOUT_S * 1000000LL) break;
    }
    mode_manager_save_switch();
    esp_restart();
}
