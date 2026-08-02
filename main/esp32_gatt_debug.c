#include <string.h>

#include "esp_log.h"
#include "nvs_flash.h"

#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"

#include "host/ble_hs.h"
#include "host/ble_uuid.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

#define BLE_GATT_UUID_SVC_ALERT        0x1802
#define BLE_GATT_UUID_SVC_BATTERY      0x180F
#define BLE_GATT_UUID_SVC_CUSTOM_TEST1 0xABCD
#define BLE_GATT_UUID_CHR_ALERT_LVL    0x2A06
#define BLE_GATT_UUID_CHR_BATTERY_LVL  0x2A19
#define BLE_GATT_UUID_CHR_CUSTOM_TEST1 0x1234

/* ------------------------------
   Advertised UUIDs
   ------------------------------ */
/** Number of advertised services */
#define GATT_ADVERTISED_SVC_NUM 3

// DECLARATION ------------------------

static const char *DEVICE_TAG  = "GATT_TAG";
static const char *LOG_TAG     = "Gatt Debug";
static const char *LOG_TAG_GAP = "GAP Debug";

// 16‑bit UUIDs
static const ble_uuid16_t uuid_svc_alert        = BLE_UUID16_INIT(BLE_GATT_UUID_SVC_ALERT);
static const ble_uuid16_t uuid_svc_battery      = BLE_UUID16_INIT(BLE_GATT_UUID_SVC_BATTERY);
static const ble_uuid16_t uuid_svc_custom_test1 = BLE_UUID16_INIT(BLE_GATT_UUID_SVC_CUSTOM_TEST1);

static const ble_uuid16_t uuid_chr_alert_lvl    = BLE_UUID16_INIT(BLE_GATT_UUID_CHR_ALERT_LVL);
static const ble_uuid16_t uuid_chr_battery_lvl  = BLE_UUID16_INIT(BLE_GATT_UUID_CHR_BATTERY_LVL);
static const ble_uuid16_t uuid_chr_custom_test1 = BLE_UUID16_INIT(BLE_GATT_UUID_CHR_CUSTOM_TEST1);

// Handles
static uint16_t s_gatt_value_handle;
static uint16_t s_battery_level_handle;

static void ble_app_init(void);
static void ble_app_on_sync(void);
static void ble_host_task(void *param);

static int gatt_access_handler(uint16_t conn_handle,
                               uint16_t attr_handle,
                               struct ble_gatt_access_ctxt *ctxt,
                               void *arg);

static void gatt_register_cb(struct ble_gatt_register_ctxt *ctxt, void *arg);

static int battery_read_handler(uint16_t conn_handle,
                                uint16_t attr_handle,
                                struct ble_gatt_access_ctxt *ctxt,
                                void *arg);

static int alert_level_handler(uint16_t conn_handle,
                               uint16_t attr_handle,
                               struct ble_gatt_access_ctxt *ctxt,
                               void *arg);

static int gap_event_handler(struct ble_gap_event *event, void *arg);

static const ble_uuid16_t adv_uuids16[] = {
    uuid_svc_alert,
    uuid_svc_battery,
    uuid_svc_custom_test1,
};

// GATT Table
// clang-format off
static struct ble_gatt_chr_def alert_chrs[] = {
    {
        .uuid = &uuid_chr_alert_lvl.u,
        .flags = BLE_GATT_CHR_F_WRITE,
        .access_cb = alert_level_handler,
    },
    { 0 }
};

static struct ble_gatt_chr_def battery_chrs[] = {
    {
        .uuid = &uuid_chr_battery_lvl.u,
        .flags = BLE_GATT_CHR_F_READ,
        .access_cb = battery_read_handler,
        .val_handle = &s_battery_level_handle,
    },
    { 0 }
};

static struct ble_gatt_chr_def custom_chrs[] = {
    {
        .uuid = &uuid_chr_custom_test1.u,
        .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_WRITE,
        .access_cb = gatt_access_handler,
        .val_handle = &s_gatt_value_handle,
    },
    { 0 }
};

static const struct ble_gatt_svc_def gatt_svcs[] = {
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &uuid_svc_alert.u,
        .characteristics = alert_chrs,
    },
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &uuid_svc_battery.u,
        .characteristics = battery_chrs,
    },
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &uuid_svc_custom_test1.u,
        .characteristics = custom_chrs,
    },
    { 0 }
};
// clang-format on

// IMPLEMENTATION ---------------------

static void gatt_register_cb(struct ble_gatt_register_ctxt *ctxt, void *arg)
{
    switch (ctxt->op) {
    case BLE_GATT_REGISTER_OP_SVC:
        ESP_LOGI(LOG_TAG,
                 "Registered service 0x%04X handle=%d",
                 ble_uuid_u16(ctxt->svc.svc_def->uuid),
                 ctxt->svc.handle);
        break;

    case BLE_GATT_REGISTER_OP_CHR:
        ESP_LOGI(LOG_TAG,
                 "Registered characteristic 0x%04X def_handle=%d val_handle=%d",
                 ble_uuid_u16(ctxt->chr.chr_def->uuid),
                 ctxt->chr.def_handle,
                 ctxt->chr.val_handle);
        break;

    case BLE_GATT_REGISTER_OP_DSC:
        ESP_LOGI(LOG_TAG,
                 "Registered descriptor 0x%04X handle=%d",
                 ble_uuid_u16(ctxt->dsc.dsc_def->uuid),
                 ctxt->dsc.handle);
        break;
    }
}

static int gatt_access_handler(uint16_t conn_handle,
                               uint16_t attr_handle,
                               struct ble_gatt_access_ctxt *ctxt,
                               void *arg)
{
    switch (ctxt->op) {
    case BLE_GATT_ACCESS_OP_READ_CHR:
        ESP_LOGI(LOG_TAG, "READ request on handle %d", attr_handle);
        // os_mbuf_append(ctxt->om, "OK", 2);   // return some data
        return 0;

    case BLE_GATT_ACCESS_OP_WRITE_CHR:
        ESP_LOGI(LOG_TAG, "WRITE request on handle %d, len=%d", attr_handle, ctxt->om->om_len);
        ESP_LOG_BUFFER_HEX(LOG_TAG, ctxt->om->om_data, ctxt->om->om_len);
        return 0;

    default:
        return BLE_ATT_ERR_UNLIKELY;
    }
}

static int alert_level_handler(uint16_t conn_handle,
                               uint16_t attr_handle,
                               struct ble_gatt_access_ctxt *ctxt,
                               void *arg)
{
    uint8_t level = ctxt->om->om_data[0];

    switch (level) {
    case 0x00:
        ESP_LOGI(LOG_TAG, "Alert Level: OFF");
        break;
    case 0x01:
        ESP_LOGI(LOG_TAG, "Alert Level: MILD");
        break;
    case 0x02:
        ESP_LOGI(LOG_TAG, "Alert Level: HIGH");
        break;
    default:
        ESP_LOGI(LOG_TAG, "Alert Level: UNKNOWN (%d)", level);
        break;
    }

    return 0;
}

static int battery_read_handler(uint16_t conn_handle,
                                uint16_t attr_handle,
                                struct ble_gatt_access_ctxt *ctxt,
                                void *arg)
{
    uint8_t level = 95;   // Example battery level (0–100)

    // os_mbuf_append(ctxt->om, &level, sizeof(level));
    ESP_LOGI(LOG_TAG, "Battery read: %d%%", level);

    return 0;
}

static int gap_event_handler(struct ble_gap_event *event, void *arg)
{
    switch (event->type) {
    case BLE_GAP_EVENT_CONNECT:
        if (event->connect.status == 0) {
            ESP_LOGI(LOG_TAG_GAP, "Connected, handle=%d", event->connect.conn_handle);
        } else {
            ESP_LOGI(LOG_TAG_GAP, "Connection failed, status=%d", event->connect.status);
            ble_app_on_sync();
        }
        return 0;

    case BLE_GAP_EVENT_DISCONNECT:
        ESP_LOGI(LOG_TAG_GAP, "Disconnected, reason=%d", event->disconnect.reason);
        ble_app_on_sync();
        return 0;

    case BLE_GAP_EVENT_MTU:
        ESP_LOGI(LOG_TAG_GAP, "MTU updated: %d", event->mtu.value);
        return 0;

    case BLE_GAP_EVENT_CONN_UPDATE:
        ESP_LOGI(LOG_TAG_GAP, "Connection parameters updated");
        return 0;

    case BLE_GAP_EVENT_CONN_UPDATE_REQ:
        ESP_LOGI(LOG_TAG_GAP, "Connection update requested by peer");
        return 0;

    case BLE_GAP_EVENT_PERIODIC_SYNC_LOST:
        ESP_LOGI(LOG_TAG_GAP, "Periodic sync lost");
        return 0;

    case BLE_GAP_EVENT_ADV_COMPLETE:
        ESP_LOGI(LOG_TAG_GAP, "Advertising complete");
        ble_app_on_sync();
        return 0;

    case BLE_GAP_EVENT_LINK_ESTAB:
        ESP_LOGI(LOG_TAG_GAP, "Link established");
        return 0;

    case BLE_GAP_EVENT_DATA_LEN_CHG:
        ESP_LOGI(LOG_TAG_GAP, "LE Data length changed");
        return 0;

    case BLE_GAP_EVENT_PARING_COMPLETE:
        ESP_LOGI(LOG_TAG_GAP, "Pairing Complete");
        return 0;

    case BLE_GAP_EVENT_ENC_CHANGE:
        ESP_LOGI(LOG_TAG_GAP, "Encryption State changed");
        return 0;

    default:
        ESP_LOGI(LOG_TAG_GAP, "Unhandled GAP event: %d", event->type);
        return 0;
    }
}

static void ble_app_init(void)
{
    ble_svc_gap_init();
    ble_svc_gap_device_name_set(DEVICE_TAG);
    ble_svc_gatt_init();

    int rc = ble_gatts_count_cfg(gatt_svcs);
    ESP_LOGI(LOG_TAG, "count_cfg rc=%d", rc);
    if (rc != 0) {
        ESP_LOGE(LOG_TAG, "ble_gatts_count_cfg failed: %d", rc);
        return;
    }

    rc = ble_gatts_add_svcs(gatt_svcs);
    ESP_LOGI(LOG_TAG, "add_svcs rc=%d", rc);
    if (rc != 0) {
        ESP_LOGE(LOG_TAG, "ble_gatts_add_svcs failed: %d", rc);
        return;
    }
}

static void ble_app_on_sync(void)
{
    ESP_LOGI(LOG_TAG, "SYNC callback fired — starting GATT and advertising");

    /* Deliberately does NOT call ble_gatts_start().
     *
     * The host already starts the GATT server itself, inside ble_hs_start(),
     * before this callback runs. Calling it a second time re-runs
     * ble_att_svr_start(), which frees and re-calloc's the attribute entry
     * pool while ble_att_svr_list still points into it - so every registered
     * attribute is left blank at its old address. That caused a NULL
     * ha_uuid dereference in ble_uuid_cmp() (GATT-1's Guru Meditation panic)
     * and, once that was worked around, an attribute table in which nothing
     * matched, so clients discovered no services at all (GATT-2).
     *
     * None of ESP-IDF's NimBLE examples call ble_gatts_start(); the intended
     * pattern is ble_gatts_count_cfg() + ble_gatts_add_svcs() at init, and a
     * sync callback that only starts advertising.
     */

    static struct ble_gap_adv_params adv_params = {0};
    adv_params.itvl_min                         = 0x20;
    adv_params.itvl_max                         = 0x40;
    adv_params.conn_mode                        = BLE_GAP_CONN_MODE_UND;
    adv_params.disc_mode                        = BLE_GAP_DISC_MODE_GEN;

    static struct ble_hs_adv_fields fields = {0};
    fields.flags                           = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    fields.name                            = (uint8_t *)DEVICE_TAG;
    fields.name_len                        = strlen(DEVICE_TAG);

    fields.uuids16             = adv_uuids16;
    fields.num_uuids16         = GATT_ADVERTISED_SVC_NUM;
    fields.uuids16_is_complete = 1;

    int rc = ble_gap_adv_set_fields(&fields);
    if (rc != 0) {
        ESP_LOGE(LOG_TAG, "ble_gap_adv_set_fields failed: %d", rc);
        return;
    }

    rc = ble_gap_adv_start(BLE_OWN_ADDR_PUBLIC,
                           NULL,
                           30 * 1000,
                           &adv_params,
                           gap_event_handler,
                           NULL);
    if (rc != 0) {
        ESP_LOGE(LOG_TAG, "ble_gap_adv_start failed: %d", rc);
    }
}

static void ble_host_task(void *param)
{
    nimble_port_run();
    nimble_port_freertos_deinit();
}

void app_main(void)
{
    esp_err_t status;

    status = nvs_flash_init();
    if (status == ESP_OK) {
        ESP_LOGI(LOG_TAG, "Flash Init");
    } else {
        ESP_LOGE(LOG_TAG, "Flash Init ERR - %d", status);
    }

    status = nimble_port_init();
    if (status == ESP_OK) {
        ESP_LOGI(LOG_TAG, "Nimble Init");
    } else {
        ESP_LOGE(LOG_TAG, "Nimble Init ERR - %d", status);
    }

    ESP_LOGI(LOG_TAG, "FW Init - %s", __TIMESTAMP__);

    // Configure ble host then init
    ble_hs_cfg.sync_cb = ble_app_on_sync;

    ble_hs_cfg.gatts_register_cb = gatt_register_cb;

    ble_app_init();

    nimble_port_freertos_init(ble_host_task);
}
