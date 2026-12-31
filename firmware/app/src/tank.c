/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Géométrie du réservoir : cylindre horizontal à section elliptique.
 *
 * La fraction remplie d'une ellipse ne dépend que de x = niveau / hauteur,
 * comme pour un cercle :
 *   f(x) = (acos(1 - 2x) - 2 (1 - 2x) sqrt(x - x^2)) / pi
 * On interpole une table de f, ce qui évite le calcul flottant. L'erreur
 * d'interpolation est d'environ 0.15 % de la capacité au maximum.
 */

#include <zephyr/sys/util.h>

#include "tank.h"

#define FILL_STEPS 32
#define FILL_ONE   65536

/* f(i / 32) x 65536 */
static const uint32_t fill_table[FILL_STEPS + 1] = {
	0,     609,   1705,  3102,  4728,  6540,  8506,  10604, 12812, 15115, 17497,
	19945, 22447, 24991, 27566, 30162, 32768, 35374, 37970, 40545, 43089, 45591,
	48039, 50421, 52724, 54932, 57030, 58996, 60808, 62434, 63831, 64927, 65536,
};

bool tank_is_configured(const struct tank_geometry *tank)
{
	return tank->height_mm > 0 && tank->width_mm > 0 && tank->length_mm > 0;
}

static uint64_t capacity_mm3(const struct tank_geometry *tank)
{
	/* pi/4 = 355/452 à 1e-7 près */
	return (uint64_t)tank->height_mm * tank->width_mm * tank->length_mm * 355 / 452;
}

uint32_t tank_capacity_l(const struct tank_geometry *tank)
{
	return (uint32_t)DIV_ROUND_CLOSEST(capacity_mm3(tank), 1000000U);
}

uint16_t tank_level_mm(const struct tank_geometry *tank, int16_t offset_mm,
		       uint16_t distance_mm)
{
	int32_t level = (int32_t)tank->height_mm + offset_mm - distance_mm;

	return (uint16_t)CLAMP(level, 0, (int32_t)tank->height_mm);
}

uint32_t tank_volume_l(const struct tank_geometry *tank, uint16_t level_mm)
{
	uint32_t pos;
	uint32_t idx;
	uint32_t fill;

	if (!tank_is_configured(tank)) {
		return 0;
	}
	if (level_mm >= tank->height_mm) {
		return tank_capacity_l(tank);
	}

	/* idx = segment de la table, reste de la division = position dedans */
	pos = (uint32_t)level_mm * FILL_STEPS;
	idx = pos / tank->height_mm;
	fill = fill_table[idx] + (uint32_t)((uint64_t)(fill_table[idx + 1] - fill_table[idx]) *
					    (pos % tank->height_mm) / tank->height_mm);

	/* Capacité en cm3 d'abord : le produit tient largement sur 64 bits */
	return (uint32_t)DIV_ROUND_CLOSEST(capacity_mm3(tank) / 1000U * fill,
					   (uint64_t)FILL_ONE * 1000U);
}
