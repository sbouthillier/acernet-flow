/* SPDX-License-Identifier: Apache-2.0 */
#ifndef APP_LORA_NODE_H_
#define APP_LORA_NODE_H_

#include <stdint.h>

#include "acernet.pb.h"

/*
 * Envoie un message au hub et attend son ACK. BLOQUANT : jusqu'à une dizaine
 * de secondes sans hub. Retourne 0 si le hub a acquitté, -ETIMEDOUT sans ACK,
 * ou une autre erreur. params_init() d'abord.
 */
int lora_node_send(uint16_t node_id, const acernet_Uplink *msg);

#endif /* APP_LORA_NODE_H_ */
