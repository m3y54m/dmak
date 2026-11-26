#include <stdbool.h>
#include "esp_bt.h"
#include "esp_log.h"
#include "esp_random.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "host/ble_hs.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "nvs_flash.h"
#include "esp_hidd.h"

#include "dmak_gap.h"
#include "dmak_role.h"

static const char *TAG = "dmak";

/* Provided by the NimBLE store/config sources but not declared in a public header. */
void ble_store_config_init(void);

static esp_hidd_dev_t *s_hid_dev;
static TaskHandle_t s_activity_task;
static volatile bool s_link_ready;

static void pairing_button_task(void *arg)
{
    bool armed = false;
    unsigned pressed_ticks = 0;
    for (;;) {
        dmak_gap_check_pairing_timeout();
        if (gpio_get_level(GPIO_NUM_9) != 0) {
            armed = true;
            pressed_ticks = 0;
        } else if (armed && ++pressed_ticks >= 10) {
            dmak_gap_open_pairing();
            armed = false;
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

static uint32_t next_delay_ms(void)
{
    uint32_t base = CONFIG_DMAK_INTERVAL_SEC * 1000UL;
    uint32_t spread = base * CONFIG_DMAK_JITTER_PCT / 100;
    if (spread == 0) {
        return base;
    }
    return base - spread + esp_random() % (2 * spread + 1);
}

static void activity_task(void *arg)
{
    for (;;) {
        if (!s_link_ready) {
            ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
            continue;
        }
        /* A notification means the link state changed: re-evaluate. */
        if (ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(next_delay_ms())) > 0) {
            continue;
        }
        if (s_link_ready) {
            ESP_LOGI(TAG, "activity");
            dmak_role.activity(s_hid_dev);
        }
    }
}

static void link_changed(bool ready)
{
    ESP_LOGI(TAG, "link %s", ready ? "ready" : "down");
    s_link_ready = ready;
    xTaskNotifyGive(s_activity_task);
}

static void hidd_event_cb(void *args, esp_event_base_t base, int32_t id, void *data)
{
    if ((esp_hidd_event_t)id == ESP_HIDD_START_EVENT) {
        ESP_ERROR_CHECK(dmak_gap_start());
    }
}

static void host_task(void *param)
{
    nimble_port_run();
    nimble_port_freertos_deinit();
}

void app_main(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_bt_controller_init(&bt_cfg));
    ESP_ERROR_CHECK(esp_bt_controller_enable(ESP_BT_MODE_BLE));
    ESP_ERROR_CHECK(esp_nimble_init());

    xTaskCreate(activity_task, "activity", 3072, NULL, 5, &s_activity_task);

    static esp_hid_raw_report_map_t report_maps[1];
    report_maps[0].data = dmak_role.report_map;
    report_maps[0].len = dmak_role.report_map_len;

    static const esp_hid_device_config_t hid_config = {
        .vendor_id = CONFIG_DMAK_PNP_VENDOR_ID,
        .product_id = CONFIG_DMAK_PNP_PRODUCT_ID,
        .version = CONFIG_DMAK_PNP_VERSION,
        .device_name = CONFIG_DMAK_DEVICE_NAME,
        .manufacturer_name = CONFIG_DMAK_MANUFACTURER,
        .serial_number = NULL,
        .report_maps = report_maps,
        .report_maps_len = 1,
    };

    dmak_gap_init(link_changed);
    const gpio_config_t button_config = {
        .pin_bit_mask = 1ULL << GPIO_NUM_9,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&button_config));
    if (xTaskCreate(pairing_button_task, "pairing_button", 3072, NULL, 5, NULL) != pdPASS) {
        ESP_LOGE(TAG, "failed to create pairing button task");
        abort();
    }
    ESP_ERROR_CHECK(esp_hidd_dev_init(&hid_config, ESP_HID_TRANSPORT_BLE, hidd_event_cb, &s_hid_dev));
    /* The HID component always exposes a Battery Service; it reads 0% (and makes
     * hosts warn about a low battery) unless set. The board is USB powered. */
    ESP_ERROR_CHECK(esp_hidd_dev_battery_set(s_hid_dev, 100));

    ble_store_config_init();
    ble_hs_cfg.store_status_cb = ble_store_util_status_rr;
    nimble_port_freertos_init(host_task);
}
