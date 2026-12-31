/* SPDX-License-Identifier: Apache-2.0 */
#ifndef APP_PARAMS_H_
#define APP_PARAMS_H_

#include <stdint.h>

#include "tank.h"

/* Numéro de noeud LoRa : 1 à 65534, 0 = non configuré (65535 réservé) */
#define PARAMS_NODE_ID_NONE 0
#define PARAMS_NODE_ID_MAX  65534

struct acerflow_params {
	uint16_t node_id;
	struct tank_geometry tank;
	/* Capteur -> sommet intérieur du réservoir ; négatif si le capteur dépasse
	 * à l'intérieur */
	int16_t sensor_offset_mm;
};

/* Charge les paramètres depuis la flash (NVS). En cas d'échec, les valeurs
 * par défaut (non configuré) restent en place. */
int params_init(void);

/* Copie cohérente des paramètres courants */
void params_get(struct acerflow_params *out);

/*
 * Modification et sauvegarde en flash. Retournent -EINVAL si la valeur est
 * hors limites, -ERANGE si le fond du réservoir est hors de portée du sonar
 * (hauteur + décalage hors de [SONAR_MIN_MM, SONAR_MAX_MM]), ou l'erreur d'écriture en flash.
 * En cas d'erreur, la valeur courante est inchangée.
 */
int params_set_node_id(uint16_t node_id);
int params_set_tank(const struct tank_geometry *tank);
int params_set_sensor_offset(int16_t offset_mm);

/* Efface tous les paramètres (retour à "non configuré") */
int params_reset(void);

#endif /* APP_PARAMS_H_ */
