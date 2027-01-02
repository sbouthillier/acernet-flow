/* SPDX-License-Identifier: Apache-2.0 */
#ifndef APP_REPORT_H_
#define APP_REPORT_H_

#include <stdbool.h>
#include <stdint.h>

struct acerflow_measurement {
	uint16_t node_id;        /* numéro de noeud LoRa, 0 = non configuré */
	bool distance_ok;
	uint16_t distance_mm;    /* capteur -> surface de l'eau */
	bool level_ok;           /* niveau et volume valides : réservoir configuré */
	uint16_t level_mm;       /* hauteur de liquide */
	uint32_t volume_l;       /* volume de liquide */
	uint8_t fill_pct;        /* volume / capacité */
	bool temp_ok;
	int32_t temp_mc;         /* milli-degrés Celsius */
	bool vbat_ok;
	int32_t vbat_mv;
	uint8_t vbat_pct;
};

/*
 * Publie une mesure : journal console, puis LoRa. BLOQUANT jusqu'à l'ACK du hub
 * (une dizaine de secondes s'il ne répond pas). Retourne 0 si la mesure est
 * acquittée ou si le numéro de noeud n'est pas configuré (rien n'est émis).
 */
int report_send(const struct acerflow_measurement *m);

#endif /* APP_REPORT_H_ */
