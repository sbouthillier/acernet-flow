/* SPDX-License-Identifier: Apache-2.0 */
#ifndef APP_TEMPERATURE_H_
#define APP_TEMPERATURE_H_

#include <stdint.h>

int temperature_init(void);

/* Lecture du DS18B20 (Vext doit être actif). Bloque ~750 ms en 12 bits. */
int temperature_read(int32_t *milli_c);

#endif /* APP_TEMPERATURE_H_ */
