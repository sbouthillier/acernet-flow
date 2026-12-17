/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Sonde DS18B20 (J1) sur bus 1-Wire IO38, via le pilote capteur de Zephyr.
 */

#include <zephyr/kernel.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/logging/log.h>

#include "temperature.h"

LOG_MODULE_REGISTER(temperature, LOG_LEVEL_INF);

static const struct device *const ds18b20 = DEVICE_DT_GET(DT_ALIAS(temp_sensor));

/* Le cycle de mesure et le shell peuvent lire la sonde en même temps */
static K_MUTEX_DEFINE(lock);

int temperature_init(void)
{
	if (!device_is_ready(ds18b20)) {
		LOG_ERR("DS18B20 / bus 1-Wire non pret");
		return -ENODEV;
	}
	return 0;
}

int temperature_read(int32_t *milli_c)
{
	struct sensor_value val;
	int ret;

	k_mutex_lock(&lock, K_FOREVER);
	ret = sensor_sample_fetch(ds18b20);
	if (ret < 0) {
		LOG_WRN("DS18B20 absent ou ne repond pas (%d)", ret);
	} else {
		ret = sensor_channel_get(ds18b20, SENSOR_CHAN_AMBIENT_TEMP, &val);
	}
	k_mutex_unlock(&lock);

	if (ret == 0) {
		*milli_c = (int32_t)sensor_value_to_milli(&val);
	}
	return ret;
}
