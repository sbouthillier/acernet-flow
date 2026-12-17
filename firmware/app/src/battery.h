/* SPDX-License-Identifier: Apache-2.0 */
#ifndef APP_BATTERY_H_
#define APP_BATTERY_H_

#include <stdint.h>

int battery_init(void);

/* Tension batterie en mV (moyenne de plusieurs conversions). */
int battery_read_mv(int32_t *mv);

/* Estimation grossière de la charge (%) pour une cellule LiFePO4 au repos. */
uint8_t battery_level_pct(int32_t mv);

#endif /* APP_BATTERY_H_ */
