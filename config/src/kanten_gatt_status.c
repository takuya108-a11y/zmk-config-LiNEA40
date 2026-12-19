#include <zephyr/kernel.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/uuid.h>

#include <zmk/event_manager.h>
#include <zmk/events/layer_state_changed.h>
#include <zmk/events/battery_state_changed.h>
#include <zmk/events/ble_active_profile_changed.h>
#include <zmk/keymap.h>
#include <zmk/battery.h>
#include <zmk/ble.h>

#define BT_UUID_KANTEN_SVC_VAL \
    BT_UUID_128_ENCODE(0x12345678, 0x1234, 0x5678, 0x1234, 0x56789abcdef0)
#define BT_UUID_KANTEN_CHR_VAL \
    BT_UUID_128_ENCODE(0x12345678, 0x1234, 0x5678, 0x1234, 0x56789abcdef1)

static struct bt_uuid_128 kanten_svc_uuid = BT_UUID_INIT_128(BT_UUID_KANTEN_SVC_VAL);
static struct bt_uuid_128 kanten_chr_uuid = BT_UUID_INIT_128(BT_UUID_KANTEN_CHR_VAL);

static bool notify_enabled = false;
static uint8_t periph_bat_cache = 0xFF;
static uint8_t status_payload[5] = { 0xAA, 0, 100, 0xFF, 2 };

static void kanten_ccc_cfg_changed(const struct bt_gatt_attr *attr, uint16_t value) {
    notify_enabled = (value == BT_GATT_CCC_NOTIFY);
}

static ssize_t read_status(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                           void *buf, uint16_t len, uint16_t offset) {
    return bt_gatt_attr_read(conn, attr, buf, len, offset, status_payload, sizeof(status_payload));
}

BT_GATT_SERVICE_DEFINE(kanten_status_svc,
    BT_GATT_PRIMARY_SERVICE(&kanten_svc_uuid),
    BT_GATT_CHARACTERISTIC(&kanten_chr_uuid.uuid,
                           BT_GATT_CHRC_READ | BT_GATT_CHRC_NOTIFY,
                           BT_GATT_PERM_READ,
                           read_status, NULL, status_payload),
    BT_GATT_CCC(kanten_ccc_cfg_changed, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
);

static void send_kanten_status(void) {
    status_payload[0] = 0xAA;
    status_payload[1] = zmk_keymap_highest_layer_active();
    status_payload[2] = zmk_battery_state_of_charge();
    status_payload[3] = periph_bat_cache;
    status_payload[4] = zmk_ble_active_profile_index();

    if (notify_enabled) {
        bt_gatt_notify(NULL, &kanten_status_svc.attrs[1], status_payload, sizeof(status_payload));
    }
}

static int kanten_event_listener(const zmk_event_t *eh) {
    const struct zmk_peripheral_battery_state_changed *pbat = as_zmk_peripheral_battery_state_changed(eh);
    if (pbat != NULL) {
        periph_bat_cache = pbat->state_of_charge;
    }
    send_kanten_status();
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(kanten_status_listener, kanten_event_listener);
ZMK_SUBSCRIPTION(kanten_status_listener, zmk_layer_state_changed);
ZMK_SUBSCRIPTION(kanten_status_listener, zmk_battery_state_changed);
ZMK_SUBSCRIPTION(kanten_status_listener, zmk_peripheral_battery_state_changed);
ZMK_SUBSCRIPTION(kanten_status_listener, zmk_ble_active_profile_changed);
