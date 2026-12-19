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

#define BT_UUID_KANTEN_SVC BT_UUID_DECLARE_16(0xFFF0)
#define BT_UUID_KANTEN_CHR BT_UUID_DECLARE_16(0xFFF1)

static bool notify_enabled = false;
static uint8_t periph_bat_cache = 0xFF;
static uint16_t active_layers_mask = 0x0001; /* Bit 0 (BASE) は常にベース */
static uint8_t status_payload[5] = { 0xAA, 0, 100, 0xFF, 2 };

static uint8_t get_effective_layer(void) {
    /* Layer 9 (KANCHOKU) が有効なら最優先 */
    if (active_layers_mask & (1U << 9)) {
        return 9;
    }
    /* Layer 8 (MODOKI) が裏でONのままでも、Layer 7〜0 の変化を優先表示する */
    for (int i = 7; i >= 0; i--) {
        if (active_layers_mask & (1U << i)) {
            return (uint8_t)i;
        }
    }
    return 0;
}

static ssize_t read_status(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                           void *buf, uint16_t len, uint16_t offset) {
    status_payload[0] = 0xAA;
    status_payload[1] = get_effective_layer();
    status_payload[2] = zmk_battery_state_of_charge();
    status_payload[3] = periph_bat_cache;
    status_payload[4] = zmk_ble_active_profile_index();
    return bt_gatt_attr_read(conn, attr, buf, len, offset, status_payload, sizeof(status_payload));
}

static void kanten_ccc_cfg_changed(const struct bt_gatt_attr *attr, uint16_t value);

BT_GATT_SERVICE_DEFINE(kanten_status_svc,
    BT_GATT_PRIMARY_SERVICE(BT_UUID_KANTEN_SVC),
    BT_GATT_CHARACTERISTIC(BT_UUID_KANTEN_CHR,
                           BT_GATT_CHRC_READ | BT_GATT_CHRC_NOTIFY,
                           BT_GATT_PERM_READ,
                           read_status, NULL, status_payload),
    BT_GATT_CCC(kanten_ccc_cfg_changed, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
);

static void send_kanten_status(void) {
    status_payload[0] = 0xAA;
    status_payload[1] = get_effective_layer();
    status_payload[2] = zmk_battery_state_of_charge();
    status_payload[3] = periph_bat_cache;
    status_payload[4] = zmk_ble_active_profile_index();

    if (notify_enabled) {
        bt_gatt_notify(NULL, &kanten_status_svc.attrs[2], status_payload, sizeof(status_payload));
    }
}

static void kanten_ccc_cfg_changed(const struct bt_gatt_attr *attr, uint16_t value) {
    notify_enabled = ((value & BT_GATT_CCC_NOTIFY) != 0);
    if (notify_enabled) {
        send_kanten_status();
    }
}

static int kanten_event_listener(const zmk_event_t *eh) {
    const struct zmk_layer_state_changed *lev = as_zmk_layer_state_changed(eh);
    if (lev != NULL && lev->layer < 16) {
        if (lev->state) {
            active_layers_mask |= (1U << lev->layer);
        } else {
            active_layers_mask &= ~(1U << lev->layer);
        }
        active_layers_mask |= 0x0001;
    }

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
