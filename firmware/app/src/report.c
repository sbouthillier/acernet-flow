/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Publication des mesures. Point d'entrée unique pour brancher plus tard le
 * lien radio (LoRa / LoRaWAN via le SX1262 du module AcerCore).
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include "report.h"

LOG_MODULE_REGISTER(report, LOG_LEVEL_INF);

int report_send(const struct acerflow_measurement *m)
{
	char dist[16] = "--";
	char level[40] = "--";
	char temp[16] = "--";
	char vbat[24] = "--";

	if (m->distance_ok) {
		snprintk(dist, sizeof(dist), "%u mm", m->distance_mm);
	}
	if (m->level_ok) {
		snprintk(level, sizeof(level), "%u mm, %u L (%u%%)", m->level_mm, m->volume_l,
			 m->fill_pct);
	}
	if (m->temp_ok) {
		int32_t abs_mc = m->temp_mc < 0 ? -m->temp_mc : m->temp_mc;

		snprintk(temp, sizeof(temp), "%s%d.%01d C", m->temp_mc < 0 ? "-" : "",
			 abs_mc / 1000, (abs_mc % 1000) / 100);
	}
	if (m->vbat_ok) {
		snprintk(vbat, sizeof(vbat), "%d mV (%u%%)", m->vbat_mv, m->vbat_pct);
	}

	LOG_INF("Noeud %u | Distance %s | Niveau %s | Temp %s | Batterie %s", m->node_id, dist,
		level, temp, vbat);

	/* TODO : encoder la mesure et l'envoyer en LoRa (SX1262 du module AcerCore) */
	return 0;
}
