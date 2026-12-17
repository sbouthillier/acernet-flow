/* SPDX-License-Identifier: Apache-2.0 */
#ifndef APP_REPORT_H_
#define APP_REPORT_H_

#include <stdbool.h>
#include <stdint.h>

struct acerflow_measurement {
	bool distance_ok;
	uint16_t distance_mm;    /* capteur -> surface de l'eau */
	bool level_ok;
	uint16_t level_mm;       /* hauteur d'eau, si CONFIG_ACERFLOW_TANK_DEPTH_MM > 0 */
	bool temp_ok;
	int32_t temp_mc;         /* milli-degrés Celsius */
	bool vbat_ok;
	int32_t vbat_mv;
	uint8_t vbat_pct;
};

/* Publie une mesure. Pour l'instant : journal console ; à terme : LoRa. */
int report_send(const struct acerflow_measurement *m);

#endif /* APP_REPORT_H_ */
