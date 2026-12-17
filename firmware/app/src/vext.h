/* SPDX-License-Identifier: Apache-2.0 */
#ifndef APP_VEXT_H_
#define APP_VEXT_H_

#include <stdbool.h>

/* Alimentation commutée Vext des capteurs (J1 DS18B20, J2 A02). */
int vext_init(void);

/*
 * Demande / relâche de Vext par un utilisateur interne (mesure, sonde).
 * Le régulateur compte les demandes : Vext reste actif tant qu'il en reste une.
 */
int vext_on(void);
int vext_off(void);

/*
 * Maintien manuel (shell) : une seule demande, indépendante des mesures.
 * vext_hold(false) ne coupe Vext que si aucune mesure n'est en cours.
 */
int vext_hold(bool on);
bool vext_is_held(void);

/* État réel de la sortie Vext. */
bool vext_is_enabled(void);

#endif /* APP_VEXT_H_ */
