/* SPDX-License-Identifier: Apache-2.0 */
#ifndef APP_UPLINK_H_
#define APP_UPLINK_H_

#include "acernet.pb.h"
#include "report.h"

/* Bits de error_flags, définis dans acernet-protocol/doc/protocole.md */
#define UPLINK_ERR_SONAR   (1U << 0)
#define UPLINK_ERR_TEMP    (1U << 1)
#define UPLINK_ERR_BATTERY (1U << 2)

/* Convertit une mesure en message AcerNet. Une valeur invalide est absente du
 * message. Sans dépendance au noyau Zephyr. */
void uplink_from_measurement(const struct acerflow_measurement *m, acernet_Uplink *out);

#endif /* APP_UPLINK_H_ */
