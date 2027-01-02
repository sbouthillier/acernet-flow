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
 *   param                      Affiche les paramètres
 *   param node <n>             Numéro de noeud LoRa
 *   param tank <h> <l> <L>     Hauteur, largeur, longueur du réservoir (mm)
 *   param offset <mm>          Distance capteur -> sommet du réservoir (négatif : dépasse dedans)
 *   param reset                Efface les paramètres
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
#include "params.h"
#include "sonar.h"
#include "tank.h"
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

	shell_print(sh, "Mesure %s", ok ? "OK" : "incomplete ou non acquittee");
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

/* ---- param --------------------------------------------------------------- */

static int parse_u16(const struct shell *sh, const char *str, uint16_t *out)
{
	int err = 0;
	unsigned long val = shell_strtoul(str, 10, &err);

	if (err != 0 || str[0] == '-' || val > UINT16_MAX) {
		shell_error(sh, "Valeur invalide : %s", str);
		return -EINVAL;
	}
	*out = (uint16_t)val;
	return 0;
}

static int cmd_param_show(const struct shell *sh, size_t argc, char **argv)
{
	struct acerflow_params p;

	/* Sous-commande inconnue : le shell appelle la commande racine */
	if (argc > 1) {
		shell_error(sh, "Parametre inconnu : %s", argv[1]);
		return -EINVAL;
	}

	params_get(&p);
	if (p.node_id == PARAMS_NODE_ID_NONE) {
		shell_print(sh, "Noeud LoRa : non configure");
	} else {
		shell_print(sh, "Noeud LoRa : %u", p.node_id);
	}
	if (tank_is_configured(&p.tank)) {
		shell_print(sh, "Reservoir  : hauteur %u, largeur %u, longueur %u mm (%u L)",
			    p.tank.height_mm, p.tank.width_mm, p.tank.length_mm,
			    tank_capacity_l(&p.tank));
	} else {
		shell_print(sh, "Reservoir  : non configure");
	}
	shell_print(sh, "Capteur    : %d mm %s du sommet du reservoir", abs(p.sensor_offset_mm),
		    p.sensor_offset_mm < 0 ? "au-dessous" : "au-dessus");
	return 0;
}

/* Affiche l'erreur d'un params_set_*(), ou les paramètres à jour */
static int param_result(const struct shell *sh, int ret)
{
	if (ret == -EINVAL) {
		shell_error(sh, "Valeur hors limites");
	} else if (ret == -ERANGE) {
		shell_error(sh, "Hauteur + decalage du capteur hors de %d-%d mm (portee du sonar)",
			    SONAR_MIN_MM, SONAR_MAX_MM);
	} else if (ret != 0) {
		shell_error(sh, "Echec ecriture en flash (%d)", ret);
	} else {
		return cmd_param_show(sh, 1, NULL);
	}
	return ret;
}

static int cmd_param_node(const struct shell *sh, size_t argc, char **argv)
{
	uint16_t node_id;

	if (parse_u16(sh, argv[1], &node_id) != 0) {
		return -EINVAL;
	}
	return param_result(sh, params_set_node_id(node_id));
}

static int cmd_param_tank(const struct shell *sh, size_t argc, char **argv)
{
	struct tank_geometry tank;

	if (parse_u16(sh, argv[1], &tank.height_mm) != 0 ||
	    parse_u16(sh, argv[2], &tank.width_mm) != 0 ||
	    parse_u16(sh, argv[3], &tank.length_mm) != 0) {
		return -EINVAL;
	}
	return param_result(sh, params_set_tank(&tank));
}

static int cmd_param_offset(const struct shell *sh, size_t argc, char **argv)
{
	int err = 0;
	long val = shell_strtol(argv[1], 10, &err);

	if (err != 0 || val < INT16_MIN || val > INT16_MAX) {
		shell_error(sh, "Valeur invalide : %s", argv[1]);
		return -EINVAL;
	}
	return param_result(sh, params_set_sensor_offset((int16_t)val));
}

static int cmd_param_reset(const struct shell *sh, size_t argc, char **argv)
{
	return param_result(sh, params_reset());
}

SHELL_STATIC_SUBCMD_SET_CREATE(sub_param,
	SHELL_CMD_ARG(node, NULL, "Numero de noeud LoRa : param node <1-65534>",
		      cmd_param_node, 2, 0),
	SHELL_CMD_ARG(tank, NULL, "Reservoir (mm) : param tank <hauteur> <largeur> <longueur>",
		      cmd_param_tank, 4, 0),
	SHELL_CMD_ARG(offset, NULL, "Capteur -> sommet du reservoir : param offset <mm>, negatif s'il depasse dedans",
		      cmd_param_offset, 2, 0),
	SHELL_CMD_ARG(reset, NULL, "Efface tous les parametres", cmd_param_reset, 1, 0),
	SHELL_SUBCMD_SET_END);

SHELL_CMD_REGISTER(param, &sub_param, "Parametres (reservoir, noeud LoRa)", cmd_param_show);
