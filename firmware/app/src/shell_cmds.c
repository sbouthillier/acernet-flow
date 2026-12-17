/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Commandes shell AcerFlow (console série USB) :
 *
 *   vext on | off | status     Maintien manuel de l'alimentation capteurs
 *   probe temp                 Lit le DS18B20 (J1)
 *   probe sonar                Lit le A02 (J2)
 *   probe battery              Lit la tension batterie
 *   probe all                  Lit tout, sans publier
 *   measure                    Cycle complet + report_send()
 *   measure auto [on | off]    Mesure périodique (état si sans argument)
 *
 * Les sondes alimentent Vext le temps de la lecture si nécessaire ; si Vext
 * est maintenu par "vext on", il reste actif après la lecture.
 */

#include <stdlib.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/shell/shell.h>

#include "battery.h"
#include "measure.h"
#include "sonar.h"
#include "temperature.h"
#include "vext.h"

/* ---- vext ---------------------------------------------------------------- */

static int cmd_vext_on(const struct shell *sh, size_t argc, char **argv)
{
	int ret = vext_hold(true);

	if (ret < 0) {
		shell_error(sh, "Echec activation Vext (%d)", ret);
		return ret;
	}
	shell_print(sh, "Vext ON (maintenu)");
	return 0;
}

static int cmd_vext_off(const struct shell *sh, size_t argc, char **argv)
{
	int ret = vext_hold(false);

	if (ret < 0) {
		shell_error(sh, "Echec coupure Vext (%d)", ret);
		return ret;
	}
	shell_print(sh, "Vext %s", vext_is_enabled() ? "toujours ON (mesure en cours)" : "OFF");
	return 0;
}

static int cmd_vext_status(const struct shell *sh, size_t argc, char **argv)
{
	shell_print(sh, "Vext %s%s", vext_is_enabled() ? "ON" : "OFF",
		    vext_is_held() ? " (maintenu par le shell)" : "");
	return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(sub_vext,
	SHELL_CMD(on, NULL, "Active et maintient Vext", cmd_vext_on),
	SHELL_CMD(off, NULL, "Relache Vext", cmd_vext_off),
	SHELL_CMD(status, NULL, "Etat de Vext", cmd_vext_status),
	SHELL_SUBCMD_SET_END);

SHELL_CMD_REGISTER(vext, &sub_vext, "Alimentation des capteurs (Vext)", cmd_vext_status);

/* ---- probe --------------------------------------------------------------- */

static int probe_temp(const struct shell *sh)
{
	int32_t mc;
	int ret = vext_on();

	if (ret < 0) {
		shell_error(sh, "Vext indisponible (%d)", ret);
		return ret;
	}
	ret = temperature_read(&mc);
	(void)vext_off();

	if (ret < 0) {
		shell_error(sh, "Temperature : pas de reponse du DS18B20 (%d)", ret);
		return ret;
	}

	int32_t abs_mc = abs(mc);

	shell_print(sh, "Temperature : %s%d.%03d C", mc < 0 ? "-" : "", abs_mc / 1000,
		    abs_mc % 1000);
	return 0;
}

static int probe_sonar(const struct shell *sh)
{
	uint16_t mm;
	int ret = vext_on();

	if (ret < 0) {
		shell_error(sh, "Vext indisponible (%d)", ret);
		return ret;
	}
	ret = sonar_measure(&mm);
	(void)vext_off();

	if (ret == -ETIMEDOUT) {
		shell_error(sh, "Distance : aucune trame du A02");
	} else if (ret == -ERANGE) {
		shell_error(sh, "Distance : hors plage (%u-%u mm)", SONAR_MIN_MM, SONAR_MAX_MM);
	} else if (ret < 0) {
		shell_error(sh, "Distance : erreur (%d)", ret);
	} else {
		shell_print(sh, "Distance : %u mm", mm);
	}
	return ret;
}

static int probe_battery(const struct shell *sh)
{
	int32_t mv;
	int ret = battery_read_mv(&mv);

	if (ret < 0) {
		shell_error(sh, "Batterie : erreur ADC (%d)", ret);
		return ret;
	}
	shell_print(sh, "Batterie : %d mV (%u%%)", mv, battery_level_pct(mv));
	return 0;
}

static int cmd_probe_temp(const struct shell *sh, size_t argc, char **argv)
{
	return probe_temp(sh);
}

static int cmd_probe_sonar(const struct shell *sh, size_t argc, char **argv)
{
	return probe_sonar(sh);
}

static int cmd_probe_battery(const struct shell *sh, size_t argc, char **argv)
{
	return probe_battery(sh);
}

static int cmd_probe_all(const struct shell *sh, size_t argc, char **argv)
{
	int ret = 0;

	/* Vext reste actif pour les deux sondes (un seul démarrage du A02) */
	if (vext_on() < 0) {
		shell_error(sh, "Vext indisponible");
		return -EIO;
	}
	ret |= probe_temp(sh);
	ret |= probe_sonar(sh);
	(void)vext_off();
	ret |= probe_battery(sh);

	return ret ? -EIO : 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(sub_probe,
	SHELL_CMD(temp, NULL, "Lit le DS18B20 (J1)", cmd_probe_temp),
	SHELL_CMD(sonar, NULL, "Lit le A02 (J2)", cmd_probe_sonar),
	SHELL_CMD(battery, NULL, "Lit la tension batterie", cmd_probe_battery),
	SHELL_CMD(all, NULL, "Lit toutes les sondes", cmd_probe_all),
	SHELL_SUBCMD_SET_END);

SHELL_CMD_REGISTER(probe, &sub_probe, "Lecture des sondes", NULL);

/* ---- measure ------------------------------------------------------------- */

static int cmd_measure(const struct shell *sh, size_t argc, char **argv)
{
	bool ok = measure_run();

	shell_print(sh, "Mesure %s", ok ? "OK" : "incomplete");
	return ok ? 0 : -EIO;
}

static int cmd_measure_auto(const struct shell *sh, size_t argc, char **argv)
{
	if (argc > 1) {
		if (strcmp(argv[1], "on") == 0) {
			measure_set_auto(true);
		} else if (strcmp(argv[1], "off") == 0) {
			measure_set_auto(false);
		} else {
			shell_error(sh, "Usage : measure auto [on|off]");
			return -EINVAL;
		}
	}
	shell_print(sh, "Mesure periodique %s (toutes les %d s)",
		    measure_auto_enabled() ? "active" : "suspendue",
		    CONFIG_ACERFLOW_MEASURE_INTERVAL_SEC);
	return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(sub_measure,
	SHELL_CMD_ARG(auto, NULL, "Mesure periodique : measure auto [on|off]",
		      cmd_measure_auto, 1, 1),
	SHELL_SUBCMD_SET_END);

SHELL_CMD_REGISTER(measure, &sub_measure, "Cycle de mesure complet", cmd_measure);
