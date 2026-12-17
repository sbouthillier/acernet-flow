/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Vext : +3.3V commuté par Q1 (P-MOS) sur VEXT_EN (IO8, actif bas), décrit
 * comme un regulator-fixed dans l'overlay. Le régulateur est éteint au boot.
 */

#include <zephyr/kernel.h>
#include <zephyr/drivers/regulator.h>
#include <zephyr/logging/log.h>

#include "vext.h"

LOG_MODULE_REGISTER(vext, LOG_LEVEL_INF);

static const struct device *const vext = DEVICE_DT_GET(DT_NODELABEL(vext));

static K_MUTEX_DEFINE(hold_lock);
static bool held;

int vext_init(void)
{
	if (!device_is_ready(vext)) {
		LOG_ERR("Regulateur Vext non pret");
		return -ENODEV;
	}
	return 0;
}

int vext_on(void)
{
	/* Bloque pendant startup-delay-us (stabilisation de C1/C2) */
	int ret = regulator_enable(vext);

	if (ret < 0) {
		LOG_ERR("Activation Vext impossible (%d)", ret);
	}
	return ret;
}

int vext_off(void)
{
	int ret = regulator_disable(vext);

	if (ret < 0) {
		LOG_ERR("Coupure Vext impossible (%d)", ret);
	}
	return ret;
}

int vext_hold(bool on)
{
	int ret = 0;

	k_mutex_lock(&hold_lock, K_FOREVER);
	if (on != held) {
		ret = on ? vext_on() : vext_off();
		if (ret == 0) {
			held = on;
		}
	}
	k_mutex_unlock(&hold_lock);
	return ret;
}

bool vext_is_held(void)
{
	return held;
}

bool vext_is_enabled(void)
{
	return regulator_is_enabled(vext);
}
