/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * AcerFlow : mesure de niveau d'eau par ultrason (A02), température
 * (DS18B20, optionnelle) et tension batterie, sur module AcerCore
 * (ESP32-S3 + SX1262).
 *
 * Toutes les CONFIG_ACERFLOW_MEASURE_INTERVAL_SEC secondes : measure_run().
 * Bouton USER : appui court = mesure immédiate.
 * Shell série (console USB) : commandes vext, probe, measure, param (voir shell_cmds.c).
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include "battery.h"
#include "button.h"
#include "led.h"
#include "measure.h"
#include "params.h"
#include "sonar.h"
#include "temperature.h"
#include "vext.h"

LOG_MODULE_REGISTER(main, LOG_LEVEL_INF);

#define MEASURE_INTERVAL_MS (CONFIG_ACERFLOW_MEASURE_INTERVAL_SEC * MSEC_PER_SEC)

int main(void)
{
	enum button_event evt;
	int64_t duration_ms;
	int64_t next_ms;
	int ret = 0;

	LOG_INF("AcerFlow (%s), mesure toutes les %d s, sonde temperature %s",
		CONFIG_BOARD_TARGET, CONFIG_ACERFLOW_MEASURE_INTERVAL_SEC,
		IS_ENABLED(CONFIG_ACERFLOW_TEMP_PROBE) ? "active" : "desactivee");

	if (led_init() < 0) {
		return 0;
	}

	/* Non bloquant : sans paramètres, la distance reste mesurée et publiée */
	(void)params_init();

	ret |= vext_init();
	ret |= battery_init();
	ret |= temperature_init();
	ret |= sonar_init();
	if (ret != 0) {
		LOG_ERR("Initialisation incomplete : verifier le devicetree");
		led_set_pattern(LED_PATTERN_ERROR);
		return 0;
	}

	next_ms = k_uptime_get();

	while (true) {
		int64_t now = k_uptime_get();

		if (now >= next_ms) {
			if (measure_auto_enabled()) {
				measure_run();
			}
			next_ms += MEASURE_INTERVAL_MS;
			if (next_ms <= k_uptime_get()) {
				next_ms = k_uptime_get() + MEASURE_INTERVAL_MS;
			}
			continue;
		}

		ret = button_wait_event(&evt, &duration_ms, K_MSEC(next_ms - now));
		if (ret != 0) {
			continue; /* -EAGAIN : c'est l'heure de la prochaine mesure */
		}

		if (evt == BUTTON_SHORT_PRESS) {
			LOG_INF("Bouton : mesure immediate");
			led_flash();
			measure_run();
		} else {
			/* Réservé : appairage / jonction LoRaWAN, mode configuration... */
			LOG_INF("Bouton : appui long (%lld ms), sans action", duration_ms);
		}
	}

	return 0;
}
