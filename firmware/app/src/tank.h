/* SPDX-License-Identifier: Apache-2.0 */
#ifndef APP_TANK_H_
#define APP_TANK_H_

#include <stdbool.h>
#include <stdint.h>

/*
 * Réservoir : cylindre horizontal à section elliptique, dimensions
 * intérieures. Tout à 0 = réservoir non configuré.
 */
struct tank_geometry {
	uint16_t height_mm;      /* axe vertical de l'ellipse */
	uint16_t width_mm;       /* axe horizontal de l'ellipse */
	uint16_t length_mm;      /* longueur du cylindre */
};

bool tank_is_configured(const struct tank_geometry *tank);

/* Capacité totale en litres : pi/4 x hauteur x largeur x longueur */
uint32_t tank_capacity_l(const struct tank_geometry *tank);

/* Hauteur de liquide (bornée à [0, hauteur]) ; offset_mm = distance entre le
 * capteur et le sommet intérieur du réservoir, négative si le capteur dépasse
 * à l'intérieur. */
uint16_t tank_level_mm(const struct tank_geometry *tank, int16_t offset_mm,
		       uint16_t distance_mm);

/* Volume de liquide en litres pour une hauteur de liquide donnée */
uint32_t tank_volume_l(const struct tank_geometry *tank, uint16_t level_mm);

#endif /* APP_TANK_H_ */
