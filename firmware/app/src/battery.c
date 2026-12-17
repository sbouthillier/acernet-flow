/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Mesure de Vbatt (2 x 14500 LiFePO4 en parallèle, 3.2 V nominal) par le pont
 * R7/R8 4.7M/4.7M sur IO3 (ADC1 canal 2). C4 100nF fournit la charge
 * nécessaire à l'échantillonnage malgré l'impédance élevée du pont.
 */

#include <zephyr/kernel.h>
#include <zephyr/drivers/adc.h>
#include <zephyr/drivers/adc/voltage_divider.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

#include "battery.h"

LOG_MODULE_REGISTER(battery, LOG_LEVEL_INF);

#define BATTERY_SAMPLES 8

static const struct voltage_divider_dt_spec vbat = VOLTAGE_DIVIDER_DT_SPEC_GET(DT_NODELABEL(vbat));

static K_MUTEX_DEFINE(lock);

int battery_init(void)
{
	int ret;

	if (!adc_is_ready_dt(&vbat.port)) {
		LOG_ERR("ADC non pret");
		return -ENODEV;
	}

	ret = adc_channel_setup_dt(&vbat.port);
	if (ret < 0) {
		LOG_ERR("Configuration du canal ADC impossible (%d)", ret);
	}
	return ret;
}

static int battery_read_mv_locked(int32_t *mv)
{
	int16_t raw;
	struct adc_sequence seq = {
		.buffer = &raw,
		.buffer_size = sizeof(raw),
	};
	int32_t sum = 0;
	int ret;

	ret = adc_sequence_init_dt(&vbat.port, &seq);
	if (ret < 0) {
		return ret;
	}

	for (int i = 0; i < BATTERY_SAMPLES; i++) {
		ret = adc_read_dt(&vbat.port, &seq);
		if (ret < 0) {
			LOG_ERR("Lecture ADC impossible (%d)", ret);
			return ret;
		}
		sum += raw;
	}

	int32_t val = sum / BATTERY_SAMPLES;

	ret = adc_raw_to_millivolts_dt(&vbat.port, &val);
	ret = ret ? ret : voltage_divider_scale_dt(&vbat, &val);
	if (ret == 0) {
		*mv = val;
	}
	return ret;
}

int battery_read_mv(int32_t *mv)
{
	int ret;

	k_mutex_lock(&lock, K_FOREVER);
	ret = battery_read_mv_locked(mv);
	k_mutex_unlock(&lock);
	return ret;
}

/* Courbe de décharge LiFePO4 typique, tension au repos (approximative) */
static const struct {
	int16_t mv;
	uint8_t pct;
} lfp_curve[] = {
	{3400, 100}, {3350, 90}, {3320, 80}, {3300, 70}, {3270, 60}, {3260, 50},
	{3250, 40},  {3220, 30}, {3200, 20}, {3000, 10}, {2500, 0},
};

uint8_t battery_level_pct(int32_t mv)
{
	if (mv >= lfp_curve[0].mv) {
		return 100;
	}

	for (size_t i = 1; i < ARRAY_SIZE(lfp_curve); i++) {
		if (mv >= lfp_curve[i].mv) {
			int32_t dmv = lfp_curve[i - 1].mv - lfp_curve[i].mv;
			int32_t dpct = lfp_curve[i - 1].pct - lfp_curve[i].pct;

			return lfp_curve[i].pct + (mv - lfp_curve[i].mv) * dpct / dmv;
		}
	}
	return 0;
}
