/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Bouton USER du module AcerCore (IO0) via le sous-système input (nœud gpio-keys du board).
 */

#include <zephyr/kernel.h>
#include <zephyr/input/input.h>
#include <zephyr/logging/log.h>

#include "button.h"

LOG_MODULE_REGISTER(button, LOG_LEVEL_INF);

#define LONG_PRESS_MS 1000

struct button_msg {
	enum button_event evt;
	int64_t duration_ms;
};

K_MSGQ_DEFINE(button_msgq, sizeof(struct button_msg), 4, 4);

static void button_input_cb(struct input_event *evt, void *user_data)
{
	static int64_t pressed_at;

	ARG_UNUSED(user_data);

	if (evt->type != INPUT_EV_KEY || evt->code != INPUT_KEY_0) {
		return;
	}

	if (evt->value) {
		pressed_at = k_uptime_get();
		return;
	}

	struct button_msg msg = {
		.duration_ms = k_uptime_get() - pressed_at,
	};

	msg.evt = (msg.duration_ms >= LONG_PRESS_MS) ? BUTTON_LONG_PRESS : BUTTON_SHORT_PRESS;

	if (k_msgq_put(&button_msgq, &msg, K_NO_WAIT) != 0) {
		LOG_WRN("Evenement bouton perdu (file pleine)");
	}
}

INPUT_CALLBACK_DEFINE(DEVICE_DT_GET(DT_PARENT(DT_ALIAS(sw0))), button_input_cb, NULL);

int button_wait_event(enum button_event *evt, int64_t *duration_ms, k_timeout_t timeout)
{
	struct button_msg msg;
	int ret = k_msgq_get(&button_msgq, &msg, timeout);

	if (ret == 0) {
		*evt = msg.evt;
		*duration_ms = msg.duration_ms;
	}
	return ret;
}
