/* SPDX-License-Identifier: Apache-2.0 */
#ifndef APP_BUTTON_H_
#define APP_BUTTON_H_

#include <zephyr/kernel.h>

enum button_event {
	BUTTON_SHORT_PRESS,
	BUTTON_LONG_PRESS,
};

/* Attend le prochain événement du bouton USER. Retourne -EAGAIN à l'expiration. */
int button_wait_event(enum button_event *evt, int64_t *duration_ms, k_timeout_t timeout);

#endif /* APP_BUTTON_H_ */
