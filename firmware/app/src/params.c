/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Paramètres d'installation (réservoir, numéro de noeud), conservés dans la
 * partition "storage" par le sous-système settings (NVS). Ils survivent au
 * redémarrage et à la mise à jour du firmware.
 */

#include <errno.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/settings/settings.h>

#include "params.h"
#include "sonar.h"

LOG_MODULE_REGISTER(params, LOG_LEVEL_INF);

#define KEY_ROOT   "acerflow"
#define KEY_NODE   "node"
#define KEY_TANK   "tank"
#define KEY_OFFSET "offset"

/* Lus par la mesure (main ou shell), écrits par le shell */
static K_MUTEX_DEFINE(lock);
static struct acerflow_params params;

static int load_value(void *dst, size_t size, size_t len, settings_read_cb read_cb, void *cb_arg)
{
	uint8_t buf[sizeof(struct tank_geometry)];
	ssize_t ret;

	if (len != size || size > sizeof(buf)) {
		return -EINVAL;
	}
	ret = read_cb(cb_arg, buf, size);
	if (ret < 0) {
		return (int)ret;
	}
	if ((size_t)ret != size) {
		return -EIO;
	}
	memcpy(dst, buf, size);
	return 0;
}

/* Appelé par settings_load_subtree() pour chaque clé, lock déjà pris */
static int params_load_cb(const char *key, size_t len, settings_read_cb read_cb, void *cb_arg)
{
	if (strcmp(key, KEY_NODE) == 0) {
		return load_value(&params.node_id, sizeof(params.node_id), len, read_cb, cb_arg);
	}
	if (strcmp(key, KEY_TANK) == 0) {
		return load_value(&params.tank, sizeof(params.tank), len, read_cb, cb_arg);
	}
	if (strcmp(key, KEY_OFFSET) == 0) {
		return load_value(&params.sensor_offset_mm, sizeof(params.sensor_offset_mm), len,
				  read_cb, cb_arg);
	}
	return -ENOENT;
}

SETTINGS_STATIC_HANDLER_DEFINE(acerflow, KEY_ROOT, NULL, params_load_cb, NULL, NULL);

int params_init(void)
{
	int ret = settings_subsys_init();

	if (ret == 0) {
		k_mutex_lock(&lock, K_FOREVER);
		ret = settings_load_subtree(KEY_ROOT);
		k_mutex_unlock(&lock);
	}
	if (ret != 0) {
		LOG_ERR("Lecture des parametres impossible (%d)", ret);
	}
	return ret;
}

void params_get(struct acerflow_params *out)
{
	k_mutex_lock(&lock, K_FOREVER);
	*out = params;
	k_mutex_unlock(&lock);
}

/* Distance capteur -> fond du réservoir mesurable par le sonar ? */
static bool in_sonar_range(uint16_t height_mm, int16_t offset_mm)
{
	int32_t depth_mm = (int32_t)height_mm + offset_mm;

	return depth_mm >= SONAR_MIN_MM && depth_mm <= SONAR_MAX_MM;
}

int params_set_node_id(uint16_t node_id)
{
	int ret;

	if (node_id == PARAMS_NODE_ID_NONE || node_id > PARAMS_NODE_ID_MAX) {
		return -EINVAL;
	}

	k_mutex_lock(&lock, K_FOREVER);
	ret = settings_save_one(KEY_ROOT "/" KEY_NODE, &node_id, sizeof(node_id));
	if (ret == 0) {
		params.node_id = node_id;
	}
	k_mutex_unlock(&lock);
	return ret;
}

int params_set_tank(const struct tank_geometry *tank)
{
	int ret;

	if (!tank_is_configured(tank)) {
		return -EINVAL;
	}

	k_mutex_lock(&lock, K_FOREVER);
	if (!in_sonar_range(tank->height_mm, params.sensor_offset_mm)) {
		ret = -ERANGE;
	} else {
		ret = settings_save_one(KEY_ROOT "/" KEY_TANK, tank, sizeof(*tank));
	}
	if (ret == 0) {
		params.tank = *tank;
	}
	k_mutex_unlock(&lock);
	return ret;
}

int params_set_sensor_offset(int16_t offset_mm)
{
	int ret;

	if (offset_mm < -SONAR_MAX_MM || offset_mm > SONAR_MAX_MM) {
		return -EINVAL;
	}

	k_mutex_lock(&lock, K_FOREVER);
	/* Sans réservoir configuré, le contrôle se fera dans params_set_tank() */
	if (tank_is_configured(&params.tank) &&
	    !in_sonar_range(params.tank.height_mm, offset_mm)) {
		ret = -ERANGE;
	} else {
		ret = settings_save_one(KEY_ROOT "/" KEY_OFFSET, &offset_mm, sizeof(offset_mm));
	}
	if (ret == 0) {
		params.sensor_offset_mm = offset_mm;
	}
	k_mutex_unlock(&lock);
	return ret;
}

int params_reset(void)
{
	static const char *const keys[] = {
		KEY_ROOT "/" KEY_NODE,
		KEY_ROOT "/" KEY_TANK,
		KEY_ROOT "/" KEY_OFFSET,
	};
	int ret = 0;

	k_mutex_lock(&lock, K_FOREVER);
	for (size_t i = 0; i < ARRAY_SIZE(keys) && ret == 0; i++) {
		ret = settings_delete(keys[i]);
	}
	if (ret == 0) {
		memset(&params, 0, sizeof(params));
	}
	k_mutex_unlock(&lock);
	return ret;
}
