/* SPDX-License-Identifier: Apache-2.0 */
#ifndef APP_SONAR_H_
#define APP_SONAR_H_

#include <stdint.h>

/* Plage utile du A02 */
#define SONAR_MIN_MM 30
#define SONAR_MAX_MM 4500

int sonar_init(void);

/*
 * Mesure de distance (Vext doit être actif) : médiane de
 * CONFIG_ACERFLOW_SONAR_SAMPLES trames valides.
 * Retourne -ETIMEDOUT si le capteur n'envoie rien, -ERANGE si toutes les
 * trames sont hors plage (zone morte < 3 cm, ou pas d'écho).
 */
int sonar_measure(uint16_t *distance_mm);

#endif /* APP_SONAR_H_ */
