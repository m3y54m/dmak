#include "dmak_gap.h"

#include <string.h>
#include "esp_log.h"
#include "esp_random.h"
#include "nvs.h"
#include "host/ble_hs.h"
#include "services/gap/ble_svc_gap.h"
#include "services/dis/ble_svc_dis.h"
#include "dmak_role.h"

#define NVS_NAMESPACE   "dmak"
#define NVS_KEY_ADDR    "addr"
#define NVS_KEY_ROLE    "role"
#define HID_SERVICE_UUID 0x1812
#define ADV_NAME_MAX_LEN 29 /* scan response payload (31) minus the 2-byte AD header */

#if CONFIG_DMAK_ROLE_MOUSE
#define ROLE_ID 1
#else
#define ROLE_ID 2
#endif

static const char *TAG = "dmak_gap";
static dmak_link_cb_t s_link_cb;

static int gap_event(struct ble_gap_event *event, void *arg);

void dmak_gap_init(dmak_link_cb_t link_cb)
{
    s_link_cb = link_cb;

    ble_hs_cfg.sm_io_cap = BLE_SM_IO_CAP_NO_IO; /* "Just Works" pairing */
    ble_hs_cfg.sm_bonding = 1;
    ble_hs_cfg.sm_mitm = 0;
    ble_hs_cfg.sm_sc = 1;
    ble_hs_cfg.sm_our_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
    ble_hs_cfg.sm_their_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
}

/* The factory address carries Espressif's OUI, so use a random static address
 * that is generated once and kept. Switching role generates a new one (and
 * drops bonds) so hosts do not mix up a mouse with a keyboard of the same
 * address. */
static esp_err_t provision_address(uint8_t addr[6])
{
    nvs_handle_t nvs;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &nvs);
    if (err != ESP_OK) {
        return err;
    }

    size_t len = 6;
    uint8_t role = 0;
    bool valid = nvs_get_blob(nvs, NVS_KEY_ADDR, addr, &len) == ESP_OK && len == 6 &&
                 nvs_get_u8(nvs, NVS_KEY_ROLE, &role) == ESP_OK && role == ROLE_ID;

    if (!valid) {
        esp_fill_random(addr, 6);
        addr[5] |= 0xC0; /* static random address: two most significant bits set */
        err = nvs_set_blob(nvs, NVS_KEY_ADDR, addr, 6);
        if (err == ESP_OK) {
            err = nvs_set_u8(nvs, NVS_KEY_ROLE, ROLE_ID);
        }
        if (err == ESP_OK) {
            err = nvs_commit(nvs);
        }
        if (err == ESP_OK) {
            ESP_LOGI(TAG, "new identity generated, clearing bonds");
            ble_store_clear();
        }
    }
    nvs_close(nvs);
    return err;
}

static esp_err_t start_advertising(void)
{
    static const ble_uuid16_t hid_uuid = BLE_UUID16_INIT(HID_SERVICE_UUID);
    const char *name = ble_svc_gap_device_name();
    size_t name_len = strlen(name);

    struct ble_hs_adv_fields adv = {0};
    adv.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    adv.appearance = dmak_role.appearance;
    adv.appearance_is_present = 1;
    adv.uuids16 = &hid_uuid;
    adv.num_uuids16 = 1;
    adv.uuids16_is_complete = 1;
    int rc = ble_gap_adv_set_fields(&adv);
    if (rc != 0) {
        ESP_LOGE(TAG, "adv_set_fields rc=%d", rc);
        return ESP_FAIL;
    }

    struct ble_hs_adv_fields rsp = {0};
    rsp.name = (const uint8_t *)name;
    rsp.name_len = name_len > ADV_NAME_MAX_LEN ? ADV_NAME_MAX_LEN : name_len;
    rsp.name_is_complete = name_len <= ADV_NAME_MAX_LEN;
    rc = ble_gap_adv_rsp_set_fields(&rsp);
    if (rc != 0) {
        ESP_LOGE(TAG, "adv_rsp_set_fields rc=%d", rc);
        return ESP_FAIL;
    }

    struct ble_gap_adv_params params = {0};
    params.conn_mode = BLE_GAP_CONN_MODE_UND;
    params.disc_mode = BLE_GAP_DISC_MODE_GEN;
    params.itvl_min = BLE_GAP_ADV_ITVL_MS(30);
    params.itvl_max = BLE_GAP_ADV_ITVL_MS(50);
    rc = ble_gap_adv_start(BLE_OWN_ADDR_RANDOM, NULL, BLE_HS_FOREVER, &params, gap_event, NULL);
    if (rc != 0 && rc != BLE_HS_EALREADY) {
        ESP_LOGE(TAG, "adv_start rc=%d", rc);
        return ESP_FAIL;
    }
    return ESP_OK;
}

static void request_relaxed_connection(uint16_t conn_handle)
{
    /* Nothing here is latency sensitive; keep the radio mostly asleep. */
    struct ble_gap_upd_params params = {
        .itvl_min = 24,  /* 30 ms */
        .itvl_max = 40,  /* 50 ms */
        .latency = 4,
        .supervision_timeout = 500, /* 5 s */
    };
    ble_gap_update_params(conn_handle, &params);
}

static int gap_event(struct ble_gap_event *event, void *arg)
{
    struct ble_gap_conn_desc desc;

    switch (event->type) {
    case BLE_GAP_EVENT_CONNECT:
        ESP_LOGI(TAG, "connect status=%d", event->connect.status);
        if (event->connect.status == 0) {
            ble_gap_security_initiate(event->connect.conn_handle);
        } else {
            start_advertising();
        }
        break;

    case BLE_GAP_EVENT_DISCONNECT:
        ESP_LOGI(TAG, "disconnect reason=%d", event->disconnect.reason);
        s_link_cb(false);
        start_advertising();
        break;

    case BLE_GAP_EVENT_ENC_CHANGE:
        ESP_LOGI(TAG, "encryption status=%d", event->enc_change.status);
        if (event->enc_change.status == 0) {
            request_relaxed_connection(event->enc_change.conn_handle);
            s_link_cb(true);
        } else {
            s_link_cb(false);
        }
        break;

    case BLE_GAP_EVENT_REPEAT_PAIRING:
        /* The host lost its bond; drop ours and pair again. */
        if (ble_gap_conn_find(event->repeat_pairing.conn_handle, &desc) == 0) {
            ble_store_util_delete_peer(&desc.peer_id_addr);
        }
        return BLE_GAP_REPEAT_PAIRING_RETRY;

    case BLE_GAP_EVENT_ADV_COMPLETE:
        start_advertising();
        break;

    case BLE_GAP_EVENT_SUBSCRIBE:
        ESP_LOGD(TAG, "subscribe attr=%d notify=%d", event->subscribe.attr_handle, event->subscribe.cur_notify);
        break;

    default:
        break;
    }
    return 0;
}

esp_err_t dmak_gap_start(void)
{
    uint8_t addr[6];
    esp_err_t err = provision_address(addr);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "address provisioning failed: %s", esp_err_to_name(err));
        return err;
    }

    int rc = ble_hs_id_set_rnd(addr);
    if (rc != 0) {
        ESP_LOGE(TAG, "set_rnd rc=%d", rc);
        return ESP_FAIL;
    }

    ble_svc_gap_device_name_set(CONFIG_DMAK_DEVICE_NAME);
    ble_svc_gap_device_appearance_set(dmak_role.appearance);
    ble_svc_dis_hardware_revision_set(CONFIG_DMAK_HW_REVISION);
    ble_svc_dis_firmware_revision_set(CONFIG_DMAK_FW_REVISION);

    ESP_LOGI(TAG, "address %02x:%02x:%02x:%02x:%02x:%02x name \"%s\"", addr[5], addr[4], addr[3], addr[2], addr[1],
             addr[0], CONFIG_DMAK_DEVICE_NAME);
    return start_advertising();
}
