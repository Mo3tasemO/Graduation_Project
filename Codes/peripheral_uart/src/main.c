/*
 * Copyright (c) 2018 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

/** @file
 *  @brief Nordic UART Bridge Service (NUS) sample
 */
#include <zephyr/types.h>
#include <zephyr/kernel.h>
#include <zephyr/drivers/uart.h>

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <soc.h>
#include <zephyr/sys/ring_buffer.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/hci.h>

#include <bluetooth/services/nus.h>


#include <zephyr/settings/settings.h>

#include <stdio.h>
#include <string.h>

#include <zephyr/logging/log.h>

#define LOG_MODULE_NAME peripheral_uart
LOG_MODULE_REGISTER(LOG_MODULE_NAME);

#define FRAME_LEN    27
#define BATCH        4
#define HEADER_BYTE  0xA0
#define FOOTER_BYTE  0xC0

#define RX_BUF_SZ    256
#define RX_BUF_CNT   3
#define RX_TIMEOUT_US 1000

#define DEVICE_NAME      CONFIG_BT_DEVICE_NAME
#define DEVICE_NAME_LEN  (sizeof(DEVICE_NAME) - 1)

#if DT_HAS_CHOSEN(nordic_nus_uart)
#define NUS_UART_NODE DT_CHOSEN(nordic_nus_uart)
#else
#error "Set chosen nordic,nus-uart in the board overlay"
#endif

static const struct device *uart = DEVICE_DT_GET(NUS_UART_NODE);

/* ---------------- UART RX -> ring buffer ---------------- */
RING_BUF_DECLARE(rx_rb, 1024);
static K_SEM_DEFINE(rx_sem, 0, 1);
static uint8_t rx_bufs[RX_BUF_CNT][RX_BUF_SZ];
static int rx_idx;
static volatile uint32_t rb_overflow;

static void uart_cb(const struct device *dev, struct uart_event *evt, void *user_data)
{
	ARG_UNUSED(user_data);

	switch (evt->type) {
	case UART_RX_RDY: {
		uint32_t put = ring_buf_put(&rx_rb,
					    evt->data.rx.buf + evt->data.rx.offset,
					    evt->data.rx.len);
		if (put < evt->data.rx.len) {
			rb_overflow += evt->data.rx.len - put;
		}
		k_sem_give(&rx_sem);
		break;
	}
	case UART_RX_BUF_REQUEST:
		rx_idx = (rx_idx + 1) % RX_BUF_CNT;
		uart_rx_buf_rsp(dev, rx_bufs[rx_idx], RX_BUF_SZ);
		break;
	case UART_RX_DISABLED:
		rx_idx = 0;
		uart_rx_enable(dev, rx_bufs[0], RX_BUF_SZ, RX_TIMEOUT_US);
		break;
	default:
		break;
	}
}

static int uart_link_init(void)
{
	if (!device_is_ready(uart)) {
		return -ENODEV;
	}

	int err = uart_callback_set(uart, uart_cb, NULL);

	if (err) {
		return err;
	}

	rx_idx = 0;
	return uart_rx_enable(uart, rx_bufs[0], RX_BUF_SZ, RX_TIMEOUT_US);
}

/* ---------------- BLE ---------------- */
static struct bt_conn *current_conn;
static struct k_work adv_work;

static const struct bt_data ad[] = {
	BT_DATA_BYTES(BT_DATA_FLAGS, (BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR)),
	BT_DATA(BT_DATA_NAME_COMPLETE, DEVICE_NAME, DEVICE_NAME_LEN),
};

static const struct bt_data sd[] = {
	BT_DATA_BYTES(BT_DATA_UUID128_ALL, BT_UUID_NUS_VAL),
};

static void adv_work_handler(struct k_work *work)
{
	ARG_UNUSED(work);

	int err = bt_le_adv_start(BT_LE_ADV_CONN_FAST_2, ad, ARRAY_SIZE(ad),
				  sd, ARRAY_SIZE(sd));
	if (err) {
		LOG_ERR("Advertising failed (err %d)", err);
		return;
	}
	LOG_INF("Advertising started");
}

static void connected(struct bt_conn *conn, uint8_t err)
{
	if (err) {
		LOG_ERR("Connection failed (0x%02x)", err);
		return;
	}
	current_conn = bt_conn_ref(conn);
	LOG_INF("Connected");
}

static void disconnected(struct bt_conn *conn, uint8_t reason)
{
	LOG_INF("Disconnected (0x%02x)", reason);
	if (current_conn) {
		bt_conn_unref(current_conn);
		current_conn = NULL;
	}
}

static void recycled_cb(void)
{
	k_work_submit(&adv_work);
}

BT_CONN_CB_DEFINE(conn_callbacks) = {
	.connected    = connected,
	.disconnected = disconnected,
	.recycled     = recycled_cb,
};

static void mtu_updated(struct bt_conn *conn, uint16_t tx, uint16_t rx)
{
	ARG_UNUSED(conn);
	LOG_INF("MTU updated: tx %u rx %u", tx, rx);
}

static struct bt_gatt_cb gatt_cb = {
	.att_mtu_updated = mtu_updated,
};

/* PC -> board direction is not used */
static void bt_receive_cb(struct bt_conn *conn, const uint8_t *const data, uint16_t len)
{
	ARG_UNUSED(conn);
	ARG_UNUSED(data);
	ARG_UNUSED(len);
}

static struct bt_nus_cb nus_cb = {
	.received = bt_receive_cb,
};

/* ---------------- Framing + BLE send ---------------- */
static volatile uint32_t ble_dropped;

/* Send a block, split if the negotiated MTU is smaller than the block. */
static void ble_send(const uint8_t *buf, uint32_t len)
{
	if (!current_conn) {
		ble_dropped++;
		return;
	}

	uint32_t max = bt_nus_get_mtu(current_conn);

	if (max == 0) {
		max = 20;
	}

	while (len) {
		uint32_t n = MIN(len, max);

		if (bt_nus_send(current_conn, buf, n)) {
			ble_dropped++;
			return;
		}
		buf += n;
		len -= n;
	}
}

static void frame_thread(void *a, void *b, void *c)
{
	uint8_t byte;
	uint8_t frame[FRAME_LEN];
	uint8_t batch[FRAME_LEN * BATCH];
	int idx = 0;
	int n = 0;

	while (1) {
		k_sem_take(&rx_sem, K_FOREVER);

		while (ring_buf_get(&rx_rb, &byte, 1)) {
			if (idx == 0 && byte != HEADER_BYTE) {
				continue;                       /* wait for header */
			}
			frame[idx++] = byte;
			if (idx < FRAME_LEN) {
				continue;
			}

			if (frame[FRAME_LEN - 1] == FOOTER_BYTE) {
				idx = 0;
				memcpy(&batch[n * FRAME_LEN], frame, FRAME_LEN);
				if (++n == BATCH) {
					n = 0;
					ble_send(batch, sizeof(batch));
				}
			} else {
				/* bad footer: shift to the next possible header */
				int k = 1;

				while (k < FRAME_LEN && frame[k] != HEADER_BYTE) {
					k++;
				}
				memmove(frame, &frame[k], FRAME_LEN - k);
				idx = FRAME_LEN - k;
			}
		}
	}
}
K_THREAD_DEFINE(frame_tid, 2048, frame_thread, NULL, NULL, NULL, 7, 0, 0);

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

	bt_gatt_cb_register(&gatt_cb);

	err = bt_nus_init(&nus_cb);
	if (err) {
		LOG_ERR("NUS init failed (err %d)", err);
		return 0;
	}

	err = uart_link_init();
	if (err) {
		LOG_ERR("UART init failed (err %d)", err);
		return 0;
	}

	k_work_init(&adv_work, adv_work_handler);
	k_work_submit(&adv_work);

	for (;;) {
		k_sleep(K_SECONDS(5));
		if (rb_overflow || ble_dropped) {
			LOG_WRN("rb_overflow %u, ble_dropped %u", rb_overflow, ble_dropped);
		}
	}
}
