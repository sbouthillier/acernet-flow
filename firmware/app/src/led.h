/* SPDX-License-Identifier: Apache-2.0 */
#ifndef APP_LED_H_
#define APP_LED_H_

enum led_pattern {
	LED_PATTERN_OFF,
	LED_PATTERN_ON,         /* fixe : test en cours        */
	LED_PATTERN_HEARTBEAT,  /* double battement : tout OK  */
	LED_PATTERN_ERROR,      /* clignotement rapide : échec */
};

int led_init(void);
void led_set_pattern(enum led_pattern pattern);
/* Bref flash par-dessus le motif courant */
void led_flash(void);

#endif /* APP_LED_H_ */
