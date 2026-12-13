/*
 * Copyright (c) 2018 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

/** @file
 *  @brief Nordic UART Service Client sample
 */

#include <errno.h>
#include <zephyr/sys/ring_buffer.h>

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/printk.h>

#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/hci.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/bluetooth/gatt.h>

#include <bluetooth/services/nus.h>
#include <bluetooth/services/nus_client.h>
#include <bluetooth/gatt_dm.h>
#include <bluetooth/scan.h>

#include <zephyr/settings/settings.h>

#include <zephyr/drivers/uart.h>

#include <zephyr/logging/log.h>

#include "leds.h"

LOG_MODULE_REGISTER(central_uart, LOG_LEVEL_INF);

#if DT_HAS_CHOSEN(nordic_nus_uart)
#define NUS_UART_NODE DT_CHOSEN(nordic_nus_uart)
#else
#error "Set chosen nordic,nus-uart in the board overlay"
#endif

/* Must match CONFIG_BT_DEVICE_NAME in peripheral_uart/prj.conf */
#define PERIPHERAL_NAME "MindSpeak_Device"

static const struct device *uart = DEVICE_DT_GET(NUS_UART_NODE);

static struct k_work scan_work;
static struct bt_conn *default_conn;
static struct bt_nus_client nus_client;

/* ---------------- BLE -> ring buffer -> UART ---------------- */
RING_BUF_DECLARE(ble_rx_rb, 4096);
static K_SEM_DEFINE(ble_rx_sem, 0, 1);
static K_SEM_DEFINE(uart_tx_done, 0, 1);
static uint8_t tx_chunk[256];
static volatile uint32_t ble_dropped;

static uint8_t ble_data_received(struct bt_nus_client *nus,
				 const uint8_t *data, uint16_t len)
{
	ARG_UNUSED(nus);

	uint32_t put = ring_buf_put(&ble_rx_rb, data, len);

	if (put < len) {
		ble_dropped += len - put;
	}
	k_sem_give(&ble_rx_sem);

	return BT_GATT_ITER_CONTINUE;
}

static void uart_cb(const struct device *dev, struct uart_event *evt, void *user_data)
{
	ARG_UNUSED(dev);
	ARG_UNUSED(user_data);

	switch (evt->type) {
	case UART_TX_DONE:
	case UART_TX_ABORTED:
		k_sem_give(&uart_tx_done);
		break;
	default:
		break;
	}
}

static void uart_tx_thread(void *a, void *b, void *c)
{
	uint32_t n;

	for (;;) {
		k_sem_take(&ble_rx_sem, K_FOREVER);

		while ((n = ring_buf_get(&ble_rx_rb, tx_chunk, sizeof(tx_chunk))) > 0) {
			if (uart_tx(uart, tx_chunk, n, SYS_FOREVER_US) == 0) {
				if (k_sem_take(&uart_tx_done, K_MSEC(200))) {
					LOG_WRN("UART TX timeout");
				}
			}
		}
	}
}
K_THREAD_DEFINE(uart_tx_tid, 1024, uart_tx_thread, NULL, NULL, NULL, 7, 0, 0);

static int uart_init(void)
{
	if (!device_is_ready(uart)) {
		LOG_ERR("UART device not ready");
		return -ENODEV;
	}

	return uart_callback_set(uart, uart_cb, NULL);   /* TX only, RX not used */
}

/* ---------------- GATT discovery ---------------- */
static void discovery_complete(struct bt_gatt_dm *dm, void *context)
{
	struct bt_nus_client *nus = context;

	LOG_INF("Service discovery completed");

	bt_nus_handles_assign(dm, nus);
	bt_nus_subscribe_receive(nus);

	bt_gatt_dm_data_release(dm);
}

static void discovery_service_not_found(struct bt_conn *conn, void *context)
{
	LOG_INF("Service not found");
}

static void discovery_error(struct bt_conn *conn, int err, void *context)
{
	LOG_WRN("Discovery error (%d)", err);
}

static struct bt_gatt_dm_cb discovery_cb = {
	.completed         = discovery_complete,
	.service_not_found = discovery_service_not_found,
	.error_found       = discovery_error,
};

static void gatt_discover(struct bt_conn *conn)
{
	int err;

	if (conn != default_conn) {
		return;
	}

	err = bt_gatt_dm_start(conn, BT_UUID_NUS_SERVICE, &discovery_cb, &nus_client);
	if (err) {
		LOG_ERR("Could not start discovery (err %d)", err);
	}
}

static void exchange_func(struct bt_conn *conn, uint8_t err,
			  struct bt_gatt_exchange_params *params)
{
	LOG_INF("MTU exchange %s", err ? "failed" : "done");
}

/* ---------------- Connection ---------------- */
static void connected(struct bt_conn *conn, uint8_t conn_err)
{
	char addr[BT_ADDR_LE_STR_LEN];
	int err;

	bt_addr_le_to_str(bt_conn_get_dst(conn), addr, sizeof(addr));

	if (conn_err) {
		LOG_INF("Failed to connect to %s (0x%02x)", addr, conn_err);

		if (default_conn == conn) {
			bt_conn_unref(default_conn);
			default_conn = NULL;
			(void)k_work_submit(&scan_work);
		}
		return;
	}

	LOG_INF("Connected: %s", addr);

	static struct bt_gatt_exchange_params exchange_params;

	exchange_params.func = exchange_func;
	err = bt_gatt_exchange_mtu(conn, &exchange_params);
	if (err) {
		LOG_WRN("MTU exchange failed (err %d)", err);
	}

	err = bt_scan_stop();
	if (err) {
		LOG_ERR("Stop scan failed (err %d)", err);
	}

	/* Security is disabled, so discover the service right away. */
	gatt_discover(conn);
}

static void disconnected(struct bt_conn *conn, uint8_t reason)
{
	LOG_INF("Disconnected (0x%02x)", reason);

	if (default_conn != conn) {
		return;
	}

	bt_conn_unref(default_conn);
	default_conn = NULL;

	(void)k_work_submit(&scan_work);
}

BT_CONN_CB_DEFINE(conn_callbacks) = {
	.connected    = connected,
	.disconnected = disconnected,
};

/* ---------------- Scanning ---------------- */
static void scan_filter_match(struct bt_scan_device_info *device_info,
			      struct bt_scan_filter_match *filter_match,
			      bool connectable)
{
	char addr[BT_ADDR_LE_STR_LEN];

	bt_addr_le_to_str(device_info->recv_info->addr, addr, sizeof(addr));
	LOG_INF("Filter matched: %s connectable: %d", addr, connectable);
}

static void scan_connecting_error(struct bt_scan_device_info *device_info)
{
	LOG_WRN("Connecting failed");
}

static void scan_connecting(struct bt_scan_device_info *device_info,
			    struct bt_conn *conn)
{
	default_conn = bt_conn_ref(conn);
}

BT_SCAN_CB_INIT(scan_cb, scan_filter_match, NULL,
		scan_connecting_error, scan_connecting);

static int scan_start(void)
{
	int err;

	(void)bt_scan_stop();
	bt_scan_filter_remove_all();

	/* Match only our headset by name. The name is in the advertising
	 * packet while the NUS UUID is in the scan response, so a combined
	 * UUID+name "match all" filter would never match a single report.
	 * GATT discovery still verifies that NUS is present after connecting.
	 */
	err = bt_scan_filter_add(BT_SCAN_FILTER_TYPE_NAME, PERIPHERAL_NAME);
	if (err) {
		LOG_ERR("Name filter cannot be added (err %d)", err);
		return err;
	}

	err = bt_scan_filter_enable(BT_SCAN_NAME_FILTER, false);
	if (err) {
		LOG_ERR("Filters cannot be enabled (err %d)", err);
		return err;
	}

	err = bt_scan_start(BT_SCAN_TYPE_SCAN_ACTIVE);
	if (err) {
		LOG_ERR("Scanning failed to start (err %d)", err);
		return err;
	}

	LOG_INF("Scan started");
	return 0;
}

static void scan_work_handler(struct k_work *item)
{
	ARG_UNUSED(item);
	(void)scan_start();
}

static void scan_init(void)
{
	/* Short connection interval (7.5 - 15 ms) for throughput. */
	static const struct bt_le_conn_param conn_param = BT_LE_CONN_PARAM_INIT(6, 12, 0, 400);

	struct bt_scan_init_param param = {
		.connect_if_match = true,
		.conn_param = &conn_param,
	};

	bt_scan_init(&param);
	bt_scan_cb_register(&scan_cb);

	k_work_init(&scan_work, scan_work_handler);
	LOG_INF("Scan module initialized");
}

static int nus_client_init(void)
{
	struct bt_nus_client_init_param init = {
		.cb = {
			.received = ble_data_received,
		}
	};

	int err = bt_nus_client_init(&nus_client, &init);

	if (err) {
		LOG_ERR("NUS client init failed (err %d)", err);
	}
	return err;
}

/* ---------------- main ---------------- */
int main(void)
{
	int err;

	err = bt_enable(NULL);
	if (err) {
		LOG_ERR("Bluetooth init failed (err %d)", err);
		return 0;
	}
	LOG_INF("Bluetooth initialized");

	if (IS_ENABLED(CONFIG_SETTINGS)) {
		settings_load();
	}

	err = uart_init();
	if (err) {
		LOG_ERR("uart_init failed (err %d)", err);
		return 0;
	}

	err = nus_client_init();
	if (err) {
		return 0;
	}

	scan_init();
	err = scan_start();
	if (err) {
		return 0;
	}

	for (;;) {
		k_sleep(K_SECONDS(5));
		if (ble_dropped) {
			LOG_WRN("ble_dropped %u", ble_dropped);
		}
	}
}