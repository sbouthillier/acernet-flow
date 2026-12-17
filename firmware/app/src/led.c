/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Thread de gestion de la LED (LED du module AcerCore) : joue un motif en boucle.
 */

#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/util.h>

#include "led.h"

LOG_MODULE_REGISTER(led, LOG_LEVEL_INF);

#define FLASH_MS 60

static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);

/* Durées en ms, alternant allumé / éteint, en commençant par allumé */
static const uint16_t pat_off[] = {0, 1000};
static const uint16_t pat_on[] = {1000, 0};
static const uint16_t pat_heartbeat[] = {80, 120, 80, 1720};
static const uint16_t pat_error[] = {100, 100};

static const struct {
	const uint16_t *steps;
	size_t len;
} patterns[] = {
	[LED_PATTERN_OFF] = {pat_off, ARRAY_SIZE(pat_off)},
	[LED_PATTERN_ON] = {pat_on, ARRAY_SIZE(pat_on)},
	[LED_PATTERN_HEARTBEAT] = {pat_heartbeat, ARRAY_SIZE(pat_heartbeat)},
	[LED_PATTERN_ERROR] = {pat_error, ARRAY_SIZE(pat_error)},
};

static atomic_t current_pattern = ATOMIC_INIT(LED_PATTERN_OFF);
static atomic_t flash_request;
static K_SEM_DEFINE(wake, 0, 1);

static void led_thread(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	while (true) {
		enum led_pattern pat = atomic_get(&current_pattern);
		bool interrupted = false;

		for (size_t i = 0; i < patterns[pat].len && !interrupted; i++) {
			uint16_t ms = patterns[pat].steps[i];

			if (ms == 0) {
				continue;
			}
			gpio_pin_set_dt(&led, (i % 2) == 0);
			/* Attente interruptible : flash ou changement de motif */
			interrupted = (k_sem_take(&wake, K_MSEC(ms)) == 0);
		}

		if (atomic_clear(&flash_request)) {
			int state = gpio_pin_get_dt(&led);

			gpio_pin_set_dt(&led, !state);
			k_sleep(K_MSEC(FLASH_MS));
			gpio_pin_set_dt(&led, state);
			k_sleep(K_MSEC(FLASH_MS));
			gpio_pin_set_dt(&led, !state);
			k_sleep(K_MSEC(FLASH_MS));
			gpio_pin_set_dt(&led, state);
		}
	}
}

K_THREAD_DEFINE(led_tid, 1024, led_thread, NULL, NULL, NULL, 7, 0, K_TICKS_FOREVER);

int led_init(void)
{
	int ret;

	if (!gpio_is_ready_dt(&led)) {
		LOG_ERR("GPIO de la LED non pret");
		return -ENODEV;
	}

	ret = gpio_pin_configure_dt(&led, GPIO_OUTPUT_INACTIVE);
	if (ret < 0) {
		LOG_ERR("Configuration LED impossible (%d)", ret);
		return ret;
	}

	k_thread_start(led_tid);
	return 0;
}

void led_set_pattern(enum led_pattern pattern)
{
	if (atomic_set(&current_pattern, pattern) != pattern) {
		k_sem_give(&wake);
	}
}

void led_flash(void)
{
	atomic_set(&flash_request, 1);
	k_sem_give(&wake);
}
