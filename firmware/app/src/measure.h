/* SPDX-License-Identifier: Apache-2.0 */
#ifndef APP_MEASURE_H_
#define APP_MEASURE_H_

#include <stdbool.h>

/* Cycle complet : Vext ON -> capteurs -> Vext OFF -> batterie -> report_send().
 * Sûr depuis plusieurs threads (main, shell). Retourne true si tout est OK,
 * envoi compris. Bloque jusqu'à l'ACK du hub (voir report_send()). */
bool measure_run(void);

/* Mesure périodique automatique (main) : active par défaut. */
void measure_set_auto(bool enabled);
bool measure_auto_enabled(void);

#endif /* APP_MEASURE_H_ */
