/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Conversion d'une mesure AcerFlow en message AcerNet (protobuf).
 */

#include "uplink.h"

void uplink_from_measurement(const struct acerflow_measurement *m, acernet_Uplink *out)
{
	acernet_WaterLevel *water = &out->data.water_level;

	*out = (acernet_Uplink)acernet_Uplink_init_zero;

	/* Toujours présent, même vide : indique au hub le type de node */
	out->which_data = acernet_Uplink_water_level_tag;
	if (m->distance_ok) {
		water->has_distance_mm = true;
		water->distance_mm = m->distance_mm;
	} else {
		out->error_flags |= UPLINK_ERR_SONAR;
	}
	if (m->level_ok) {
		water->has_level_mm = true;
		water->level_mm = m->level_mm;
	}

	if (m->temp_ok) {
		/* Milli-degrés -> dixièmes, arrondi au plus proche */
		out->has_temperature_dc = true;
		out->temperature_dc = (m->temp_mc + (m->temp_mc < 0 ? -50 : 50)) / 100;
	} else {
#ifdef CONFIG_ACERFLOW_TEMP_PROBE
		out->error_flags |= UPLINK_ERR_TEMP;
#endif
	}

	if (m->vbat_ok) {
		out->has_battery_mv = true;
		out->battery_mv = m->vbat_mv > 0 ? (uint32_t)m->vbat_mv : 0;
	} else {
		out->error_flags |= UPLINK_ERR_BATTERY;
	}
}
