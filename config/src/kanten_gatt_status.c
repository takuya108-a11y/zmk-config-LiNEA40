#include <zephyr/kernel.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/uuid.h>

#include <zmk/keymap.h>
#include <zmk/battery.h>
#include <zmk/ble.h>

#define BT_UUID_KANTEN_SVC BT_UUID_DECLARE_16(0xFFF0)
#define BT_UUID_KANTEN_CHR BT_UUID_DECLARE_16(0xFFF1)

static uint8_t status_payload[5] = { 0xAA, 0, 100, 0xFF, 2 };

static uint8_t read_current_layer(void) {
    zmk_keymap_layers_state_t state = zmk_keymap_layer_state();
    for (int i = 15; i >= 0; i--) {
        if (state & (1U << i)) {
            return (uint8_t)i;
        }
    }
    return 0;
}

static ssize_t read_status(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                           void *buf, uint16_t len, uint16_t offset) {
    status_payload[0] = 0xAA;
    status_payload[1] = read_current_layer();
    status_payload[2] = zmk_battery_state_of_charge();
    status_payload[3] = 0xFF;
    status_payload[4] = zmk_ble_active_profile_index();
    return bt_gatt_attr_read(conn, attr, buf, len, offset, status_payload, sizeof(status_payload));
}

BT_GATT_SERVICE_DEFINE(kanten_status_svc,
    BT_GATT_PRIMARY_SERVICE(BT_UUID_KANTEN_SVC),
    BT_GATT_CHARACTERISTIC(BT_UUID_KANTEN_CHR,
                           BT_GATT_CHRC_READ,
                           BT_GATT_PERM_READ,
                           read_status, NULL, status_payload),
);

