/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Capteur ultrasonique étanche DYP A02 (J2) sur UART1, 9600 8N1.
 *
 * Le capteur monté est un A0221AT, version "UART contrôlée" (A02YYT) : il reste muet tant qu'on ne déclenche pas une mesure par un
 * front descendant ou un octet sur sa broche RX. On envoie donc 0x55 toutes
 * les ~100 ms pendant la mesure. La version "UART auto" (A02YYUW) émet seule
 * en continu ; le déclenchement la fait passer en valeur temps réel, sans
 * gêner la lecture. Les deux répondent en trames de 4 octets :
 *   0xFF | DATA_H | DATA_L | SUM   avec SUM = (0xFF + DATA_H + DATA_L) & 0xFF
 * et distance = DATA_H * 256 + DATA_L en mm.
 *
 * Déclenchement par 0x55 validé sur la carte (pas de datasheet officiel ;
 * d'après la doc DYP de la famille A02, tout octet devrait convenir).
 */

#include <stdlib.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

#include "sonar.h"

LOG_MODULE_REGISTER(sonar, LOG_LEVEL_INF);

#define FRAME_HEADER 0xFF
#define FRAME_LEN    4

/* Déclenchement d'une mesure (version UART contrôlée) */
#define TRIGGER_BYTE      0x55
#define TRIGGER_PERIOD_MS 100

static const struct device *const uart = DEVICE_DT_GET(DT_ALIAS(sonar_uart));

K_MSGQ_DEFINE(sonar_msgq, sizeof(uint16_t), CONFIG_ACERFLOW_SONAR_SAMPLES, 2);

/* Le cycle de mesure et le shell peuvent lire le capteur en même temps */
static K_MUTEX_DEFINE(lock);

static uint8_t frame[FRAME_LEN];
static size_t frame_idx;

static void parse_byte(uint8_t c)
{
	if (frame_idx == 0 && c != FRAME_HEADER) {
		return;
	}
	frame[frame_idx++] = c;
	if (frame_idx < FRAME_LEN) {
		return;
	}

	if (((frame[0] + frame[1] + frame[2]) & 0xFF) == frame[3]) {
		uint16_t mm = ((uint16_t)frame[1] << 8) | frame[2];

		(void)k_msgq_put(&sonar_msgq, &mm, K_NO_WAIT);
		frame_idx = 0;
		return;
	}

	/* Somme invalide : resynchronisation sur le prochain 0xFF de la trame */
	size_t i;

	for (i = 1; i < FRAME_LEN && frame[i] != FRAME_HEADER; i++) {
	}
	frame_idx = FRAME_LEN - i;
	memmove(frame, &frame[i], frame_idx);
}

static void uart_isr(const struct device *dev, void *user_data)
{
	uint8_t buf[16];
	int len;

	ARG_UNUSED(user_data);

	if (!uart_irq_update(dev) || !uart_irq_rx_ready(dev)) {
		return;
	}

	while ((len = uart_fifo_read(dev, buf, sizeof(buf))) > 0) {
		for (int i = 0; i < len; i++) {
			parse_byte(buf[i]);
		}
	}
}

int sonar_init(void)
{
	int ret;

	if (!device_is_ready(uart)) {
		LOG_ERR("UART du sonar non prete");
		return -ENODEV;
	}

	uart_irq_rx_disable(uart);
	ret = uart_irq_callback_user_data_set(uart, uart_isr, NULL);
	if (ret < 0) {
		LOG_ERR("Callback UART impossible (%d)", ret);
	}
	return ret;
}

static int cmp_u16(const void *a, const void *b)
{
	return (int)*(const uint16_t *)a - (int)*(const uint16_t *)b;
}

static int sonar_measure_locked(uint16_t *distance_mm)
{
	uint16_t samples[CONFIG_ACERFLOW_SONAR_SAMPLES];
	size_t count = 0;
	unsigned int frames = 0;
	int64_t deadline = k_uptime_get() + CONFIG_ACERFLOW_SONAR_TIMEOUT_MS;
	uint8_t dummy;

	/* Vide la FIFO matérielle et repart d'une trame propre */
	while (uart_fifo_read(uart, &dummy, 1) > 0) {
	}
	frame_idx = 0;
	k_msgq_purge(&sonar_msgq);
	uart_irq_rx_enable(uart);

	while (count < ARRAY_SIZE(samples)) {
		int64_t remaining = deadline - k_uptime_get();
		uint16_t mm;

		if (remaining <= 0) {
			break;
		}

		/* Nouveau déclenchement si aucune trame n'arrive dans la période */
		uart_poll_out(uart, TRIGGER_BYTE);
		if (k_msgq_get(&sonar_msgq, &mm, K_MSEC(MIN(remaining, TRIGGER_PERIOD_MS))) != 0) {
			continue;
		}
		frames++;
		if (mm >= SONAR_MIN_MM && mm <= SONAR_MAX_MM) {
			samples[count++] = mm;
		} else {
			LOG_DBG("Trame hors plage : %u mm", mm);
		}
	}

	uart_irq_rx_disable(uart);

	if (frames == 0) {
		LOG_WRN("Aucune trame du A02 (cable J2 ?)");
		return -ETIMEDOUT;
	}
	if (count == 0) {
		LOG_WRN("%u trame(s), toutes hors plage", frames);
		return -ERANGE;
	}

	qsort(samples, count, sizeof(samples[0]), cmp_u16);
	*distance_mm = samples[count / 2];

	LOG_DBG("%u trames, %u valides, min %u / max %u mm", frames, count, samples[0],
		samples[count - 1]);
	return 0;
}

int sonar_measure(uint16_t *distance_mm)
{
	int ret;

	k_mutex_lock(&lock, K_FOREVER);
	ret = sonar_measure_locked(distance_mm);
	k_mutex_unlock(&lock);
	return ret;
}
