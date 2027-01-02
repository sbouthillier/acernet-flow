/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Publication des mesures : journal console, puis envoi LoRa au hub.
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include "lora_node.h"
#include "params.h"
#include "report.h"
#include "uplink.h"

LOG_MODULE_REGISTER(report, LOG_LEVEL_INF);

int report_send(const struct acerflow_measurement *m)
{
	acernet_Uplink msg;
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

	if (m->node_id == PARAMS_NODE_ID_NONE) {
		LOG_WRN("Mesure non transmise : regler le numero de noeud (param node)");
		return 0;
	}
	uplink_from_measurement(m, &msg);
	return lora_node_send(m->node_id, &msg);
}
