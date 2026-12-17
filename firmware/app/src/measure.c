/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Cycle de mesure AcerFlow.
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>

#include "battery.h"
#include "led.h"
#include "measure.h"
#include "report.h"
#include "sonar.h"
#include "temperature.h"
#include "vext.h"

LOG_MODULE_REGISTER(measure, LOG_LEVEL_INF);

static K_MUTEX_DEFINE(lock);
static atomic_t auto_enabled = ATOMIC_INIT(1);

bool measure_run(void)
{
	struct acerflow_measurement m = {0};
	int32_t vbat_mv;
	bool ok;

	k_mutex_lock(&lock, K_FOREVER);
	led_set_pattern(LED_PATTERN_ON);

	if (vext_on() == 0) {
		/* Le DS18B20 convertit (~750 ms) pendant que le A02 démarre */
		if (IS_ENABLED(CONFIG_ACERFLOW_TEMP_PROBE)) {
			m.temp_ok = (temperature_read(&m.temp_mc) == 0);
		}
		m.distance_ok = (sonar_measure(&m.distance_mm) == 0);
		(void)vext_off();
	}

	if (battery_read_mv(&vbat_mv) == 0) {
		m.vbat_ok = true;
		m.vbat_mv = vbat_mv;
		m.vbat_pct = battery_level_pct(vbat_mv);
	}

	if (m.distance_ok && CONFIG_ACERFLOW_TANK_DEPTH_MM > 0) {
		m.level_ok = true;
		m.level_mm = (m.distance_mm < CONFIG_ACERFLOW_TANK_DEPTH_MM)
				     ? CONFIG_ACERFLOW_TANK_DEPTH_MM - m.distance_mm
				     : 0;
	}

	(void)report_send(&m);

	ok = m.distance_ok && m.vbat_ok && (m.temp_ok || !IS_ENABLED(CONFIG_ACERFLOW_TEMP_PROBE));
	led_set_pattern(ok ? LED_PATTERN_HEARTBEAT : LED_PATTERN_ERROR);
	k_mutex_unlock(&lock);

	return ok;
}

void measure_set_auto(bool enabled)
{
	atomic_set(&auto_enabled, enabled);
}

bool measure_auto_enabled(void)
{
	return atomic_get(&auto_enabled) != 0;
}
